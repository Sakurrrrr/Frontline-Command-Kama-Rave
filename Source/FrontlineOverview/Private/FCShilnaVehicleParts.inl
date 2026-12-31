#pragma once
#include "FCShilnaVehiclePartsData.inl"
#include "Misc/PackageName.h"

namespace
{
UStaticMesh* FCLoadShilnaDriveMesh(int32 Slot,const TCHAR* Suffix)
{
    const FString Name=FString::Printf(TEXT("SM_SR_V%03d%s"),Slot,Suffix);
    const FString Package=TEXT("/Game/Frontline/ShilnaFieldRevision/Units/")+Name;
    if(!FPackageName::DoesPackageExist(Package))return nullptr;
    return LoadObject<UStaticMesh>(nullptr,*(Package+TEXT(".")+Name));
}
bool FCEqualDriveVisualBounds(const FBox& A,const FBox& B)
{
    return A.IsValid&&B.IsValid&&(A.Min-B.Min).GetAbsMax()<=.75&&(A.Max-B.Max).GetAbsMax()<=.75;
}
}
void AFCFullPortUnit::ResetShilnaVehicleArt()
{
    if(IsValid(CascadeBarrel.Get()))CascadeBarrel->DestroyComponent();
    CascadeSlot=INDEX_NONE;bCascadeReady=false;
    CascadeBarrel=nullptr;BarrelRest=FVector::ZeroVector;
    if(IsValid(ShilnaSwivelArt.Get()))ShilnaSwivelArt->DestroyComponent();
    for(UStaticMeshComponent* Wheel:ShilnaDriveWheels)if(IsValid(Wheel))Wheel->DestroyComponent();
    ShilnaSwivelArt=nullptr;ShilnaDriveWheels.Reset();ShilnaWheelMotion.Reset();
    ShilnaDriveBody=nullptr;ShilnaFarChassis=nullptr;ShilnaSocket=FVector::ZeroVector;
    bShilnaFieldVehicle=bShilnaTracked=bShilnaDriveDetailed=false;
    ShilnaDriveLength=0.;
    ShilnaDrive.Reset(CosmeticTravelMeters*100.,VisualMotion.YawRadians);
    ShilnaSwivel.Reset(VisualMotion.YawRadians);
}
bool AFCFullPortUnit::ApplyShilnaVehicleParts(int32 Slot,const FBox& FullBounds)
{
    const auto* Row=FCShilnaDriveArt::Find(Slot);
    if(!Row||Row->Count<4||Row->Count>16||!Art||!Model)return false;
    auto* DriveBody=FCLoadShilnaDriveMesh(Slot,TEXT("_DriveBody"));
    if(!IsValid(DriveBody))return false;
    UStaticMesh* FarBody=Row->Swivels?FCLoadShilnaDriveMesh(Slot,TEXT("_Chassis")):Model->GetStaticMesh().Get();
    auto* Swivel=Row->Swivels?FCLoadShilnaDriveMesh(Slot,TEXT("_Swivel")):nullptr;
    if(!IsValid(FarBody)||(Row->Swivels&&!IsValid(Swivel)))return false;
    const FVector Mount(Row->Px,Row->Py,Row->Pz);
    FBox Union=DriveBody->GetBoundingBox();
    UStaticMesh* WheelMesh[16]{};
    for(int32 I=0;I<Row->Count;++I)
    {
        const auto& W=Row->Wheels[I];
        const FString Suffix=FString::Printf(TEXT("_DriveWheel%02d"),I);
        auto* Mesh=FCLoadShilnaDriveMesh(Slot,*Suffix);
        if(!IsValid(Mesh)||W.R<=0.)return false; // Commit no visual change until every part is valid.
        WheelMesh[I]=Mesh;
        Union+=Mesh->GetBoundingBox().ShiftBy(FVector(W.X,W.Y,W.Z));
    }
    FBox Far=FarBody->GetBoundingBox();
    if(Swivel)
    {
        const FBox Upper=Swivel->GetBoundingBox().ShiftBy(Mount);
        Union+=Upper;Far+=Upper;
    }
    if(!FCEqualDriveVisualBounds(Union,FullBounds)||!FCEqualDriveVisualBounds(Far,FullBounds))return false;
    const auto AddPart=[&](UStaticMesh* Mesh,FVector Position,FName Tag,bool bVisible)
    {
        auto* Comp=NewObject<UStaticMeshComponent>(this,MakeUniqueObjectName(this,UStaticMeshComponent::StaticClass(),FName(TEXT("FieldVehicleDisplayPart"))));
        Comp->SetupAttachment(Art);
        Comp->SetMobility(EComponentMobility::Movable);
        Comp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Comp->SetGenerateOverlapEvents(false);
        Comp->SetCanEverAffectNavigation(false);
        Comp->ComponentTags.Add(Tag);
        Comp->SetStaticMesh(Mesh);
        Comp->SetRelativeLocation(SplitVisualOffset+Position*SplitVisualScale);
        Comp->SetRelativeScale3D(FVector(SplitVisualScale));
        Comp->SetVisibility(bVisible);
        AddInstanceComponent(Comp);
        Comp->RegisterComponent();
        return Comp;
    };
    bShilnaTracked=Row->Tracked;
    ShilnaFarChassis=FarBody; ShilnaDriveBody=DriveBody;
    Model->SetStaticMesh(FarBody);
    if(Swivel)
    {
        ShilnaSwivelArt=AddPart(Swivel,Mount,TEXT("Frontline.VehicleSwivel"),true);
        SwivelRest=ShilnaSwivelArt->GetRelativeLocation();
        ShilnaSocket=FVector(Row->Sx,Row->Sy,Row->Sz);
    }
    for(int32 I=0;I<Row->Count;++I)
    {
        const auto& W=Row->Wheels[I];
        ShilnaDriveWheels.Add(AddPart(WheelMesh[I],FVector(W.X,W.Y,W.Z),TEXT("Frontline.FieldDriveWheel"),false));
        const double Scale=SplitVisualScale*ModelScalePivot->GetComponentScale().Z;
        ShilnaWheelMotion.Add({Scale*W.X,Scale*W.R,0.,W.Steers});
    }
    UE_LOG(LogTemp,Display,TEXT("FRONTLINE_SHILNA_VEHICLE_PARTS unit=%d slot=%d swivel=%d wheels=%d tracked=%d source_bounds_match=1"),
        UnitId,Slot,Swivel?1:0,Row->Count,bShilnaTracked?1:0);
    return true;
}
void AFCFullPortUnit::ApplyShilnaVehicleDetail(double Distance,bool bReduced)
{
    if(ShilnaDriveWheels.IsEmpty()||!ShilnaDriveBody||!ShilnaFarChassis)return;
    const double Radius=.5*ShilnaDriveLength;
    const bool bDetail=FCRustCosmeticMotion::KeepDetailedWheelArt(Radius,Distance,bShilnaDriveDetailed,bReduced);
    if(bDetail==bShilnaDriveDetailed)return;
    bShilnaDriveDetailed=bDetail;
    Model->SetStaticMesh(bDetail?ShilnaDriveBody.Get():ShilnaFarChassis.Get());
    if(bCascadeReady&&ShilnaSwivelArt)ShilnaSwivelArt->SetVisibility(bDetail,true);
    if(bDetail)
    {
        FCShilnaVehicleMotion::Pose P;
        P.Steering=ShilnaDrive.Steer;
        if(bCascadeReady)AdvanceShilnaSwivel(0.);
        AdvanceShilnaVehicleWheels(P);
    }
    for(UStaticMeshComponent* Wheel:ShilnaDriveWheels)if(IsValid(Wheel))Wheel->SetVisibility(bDetail);
}
void AFCFullPortUnit::AdvanceShilnaVehicleWheels(const FCShilnaVehicleMotion::Pose& Pose)
{
    for(int32 I=0;I<ShilnaWheelMotion.Num();++I)
    {
        auto& W=ShilnaWheelMotion[I];
        W.Angle=FCShilnaVehicleMotion::WheelAngle(W.Angle,Pose,W.Radius,W.Side,bShilnaTracked);
        if(!bShilnaDriveDetailed||!IsValid(ShilnaDriveWheels[I].Get()))continue;
        const FQuat Roll(FVector::ForwardVector,W.Angle);
        const FQuat Steer(FVector::UpVector,W.bSteers?Pose.FrontAngle(W.Side,ShilnaDriveLength):0.);
        ShilnaDriveWheels[I]->SetRelativeRotation((Steer*Roll).GetNormalized());
    }
}
TOptional<FVector> AFCFullPortUnit::GetCombatPresentationSocket() const
{
    if(!IsValid(ShilnaSwivelArt.Get())||!ShilnaSwivelArt->IsVisible()||IsHidden())return {};
    // This point is for the game's rendered accent and audio, not gameplay.
    // Reject malformed old art; a point outside the visible split mesh gets moved
    // no farther than its own bounds before applying the already-scaled transform.
    const auto* Source=IsValid(CascadeBarrel.Get())?CascadeBarrel.Get():ShilnaSwivelArt.Get();
    const auto* Mesh=Source->GetStaticMesh().Get();
    if(!IsValid(Mesh)||ShilnaSocket.ContainsNaN())return {};
    const FBox B=Mesh->GetBoundingBox();
    if(!B.IsValid)return {};
    const FVector P=Source->GetComponentTransform().TransformPosition(B.GetClosestPointTo(ShilnaSocket));
    return P.ContainsNaN()?TOptional<FVector>():TOptional<FVector>(P);
}
void AFCFullPortUnit::AdvanceShilnaSwivel(double Frame)
{
    if(!IsValid(ShilnaSwivelArt.Get()))return;
    const double Wanted=UnitMotion.AimAge<.72?UnitMotion.TargetYaw:VisualMotion.YawRadians;
    // The split asset's native forward is local +Y. Its parent already applies that calibration.
    const double Yaw=ShilnaSwivel.Step(Wanted,VisualMotion.YawRadians,Frame);
    if(bCascadeReady&&!bShilnaDriveDetailed)return;
    if(CascadeBarrel){
        const auto G=UnitMotion.Gun(MotionClass);
        const FQuat Elevation(FVector::ForwardVector,G.Pitch);
        ShilnaSwivelArt->SetRelativeRotation(FQuat(FVector::UpVector,Yaw));
        const double Stroke=FMath::Min(35.,.18*CascadeBarrel->GetStaticMesh()->GetBoundingBox().GetSize().Y);
        CascadeBarrel->SetRelativeLocationAndRotation(BarrelRest-Elevation.RotateVector(FVector(0.,Stroke*G.Kick,0.)),Elevation);
        return;
    }
    const double Kick=FCUnitMotion::Pulse(UnitMotion.FireAge,.045,.30);
    const FQuat Rotation=FQuat(FVector::UpVector,Yaw)*FQuat(FVector::ForwardVector,.038*Kick);
    ShilnaSwivelArt->SetRelativeLocationAndRotation(SwivelRest-Rotation.RotateVector(FVector(0.,MotionSize*.037*Kick,0.)),Rotation);
}
