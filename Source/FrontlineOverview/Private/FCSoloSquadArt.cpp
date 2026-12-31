#include "FCFullPortUnits.h"
#include "Engine/World.h"
#include "FCBoardEnvironmentWorld.h"
#include "FCSoloSquadArt.h"
#include "FCRustCosmeticMotion.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Components/SceneComponent.h"

namespace {
FTransform MemberBase(int Index,int Count,int32 Id)
{
    const auto P=FCSoloSquadArt::Place(Index,Count,static_cast<unsigned>(Id));
    return FTransform(FQuat(FVector::UpVector,P.Yaw),FVector(P.X,P.Y,0));
}
}
void AFCFullPortUnit::ClearSquadArt()
{
    for(UInstancedStaticMeshComponent* Component:SquadArtBatches)if(IsValid(Component))
    {
        RemoveInstanceComponent(Component);
        Component->DestroyComponent();
    }
    SquadArtBatches.Reset();
    SquadMemberBases.Reset();
    CosmeticSquadCount=0;SquadNear=false;SquadUpdateDebt=0.;SquadFigureHeight=0.;
}
void AFCFullPortUnit::BuildSquadArt(int32 Count,UStaticMesh* Whole,const FBox& Bounds)
{
    if(!FCSoloSquadArt::ValidCount(Count)||!IsValid(Whole)||!Bounds.IsValid||!Art||!GetWorld())return;
    if(!SquadArtBatches.IsEmpty())ClearSquadArt();
    const bool bField=bShilnaTerrainPresentation&&FCBoardEnvironment::ForWorld(GetWorld())!=nullptr;
    SquadFigureHeight=Bounds.GetSize().Z*SplitVisualScale*(bField?ModelScalePivot->GetComponentScale().Z:1.0);
    const FTransform Rest(FQuat::Identity,SplitVisualOffset,FVector(SplitVisualScale));
    TArray<FTransform> Instances; Instances.Reserve(Count-1);
    SquadMemberBases.Reserve(Count-1);
    for(int32 I=1;I<Count;++I)
    {
        FTransform Base=MemberBase(I,Count,UnitId);
        if(bField)Base.SetTranslation(Base.GetTranslation()*2.2); // same corrected head-to-head spacing at close zoom
        SquadMemberBases.Add(Base);Instances.Add(Rest*Base);
    }
    // Batch 0: complete static silhouettes for far view / fallback.
    // 1,2,3: torso and two animated legs. No child actor or new selection shape.
    const TCHAR* BatchTags[]={TEXT("Frontline.SquadCombined"),TEXT("Frontline.SquadBodies"),
        TEXT("Frontline.SquadLeft"),TEXT("Frontline.SquadRight")};
    UStaticMesh* Meshes[]={Whole,Model->GetStaticMesh().Get(),LeftFoot->GetStaticMesh().Get(),RightFoot->GetStaticMesh().Get()};
    const int32 Batches=bRustFootPartsLoaded?4:1;
    for(int32 Index=0;Index<Batches;++Index)
    {
        if(!IsValid(Meshes[Index])){ClearSquadArt();return;}
        auto* C=NewObject<UInstancedStaticMeshComponent>(this);
        if(!C){ClearSquadArt();return;}
        C->SetupAttachment(Art);
        C->SetMobility(EComponentMobility::Movable);
        C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        C->SetCollisionResponseToAllChannels(ECR_Ignore); C->SetGenerateOverlapEvents(false);
        C->SetCanEverAffectNavigation(false); C->SetCastShadow(false);
        C->ComponentTags.Add(FName(TEXT("Frontline.CosmeticSquad")));C->ComponentTags.Add(FName(BatchTags[Index]));
        C->SetStaticMesh(Meshes[Index]); C->SetVisibility(Index==0);
        C->AddInstances(Instances,false,false,false);
        AddInstanceComponent(C); C->RegisterComponent();SquadArtBatches.Add(C);
        if(C->GetInstanceCount()!=Count-1){ClearSquadArt();return;}
    }
    CosmeticSquadCount=Count;
    SetSquadDetail(0.,false);
}
void AFCFullPortUnit::SetSquadDetail(double Distance,bool bReduced)
{
    if(SquadArtBatches.Num()!=4||CosmeticSquadCount<2)return;
    const bool Next=FCSoloSquadArt::UseSplit(SquadFigureHeight,Distance,SquadNear,bReduced);
    if(Next==SquadNear)return;
    SquadNear=Next;
    SquadArtBatches[0]->SetVisibility(!Next);
    for(int32 I=1;I<4;++I)SquadArtBatches[I]->SetVisibility(Next);
    if(Next)UpdateSquadPose(0.,true);
}
void AFCFullPortUnit::UpdateSquadPose(double Dt,bool bForce)
{
    if(!SquadNear||SquadArtBatches.Num()!=4||!bRustFootPartsLoaded||IsHidden())return;
    // At most 24 updates per simulation second. Three batched transform uploads,
    // never one component/scene proxy per member and never an actor tick per member.
    constexpr double Period=1./24.;
    SquadUpdateDebt+=FMath::Max(0.,Dt);
    if(!bForce && SquadUpdateDebt<Period)return;
    SquadUpdateDebt=FMath::Fmod(SquadUpdateDebt,Period);
    if(SquadMemberBases.Num()!=CosmeticSquadCount-1)return;
    TArray<FTransform,TInlineAllocator<14>> Bodies,Lefts,Rights;
    for(int32 J=0;J<SquadMemberBases.Num();++J)
    {
        const int32 Figure=UnitId%8+J+1;
        const bool FieldGait=ShilnaFootRig.Valid();
        const auto Pose=FieldGait?FCShilnaFootMotion::Sample(ShilnaFootClock,ShilnaFootRig,CosmeticClock,VisualMotion.Weight,Figure):FCShilnaFootMotion::Pose{};
        const auto P=FieldGait?FCRustCosmeticMotion::Pose{}:FCRustCosmeticMotion::FootTorso(CosmeticTravelMeters,CosmeticClock,VisualMotion.Weight,Figure);
        const auto Swing=FieldGait?FCRustCosmeticMotion::StridePose{}:FCRustCosmeticMotion::FootStride(CosmeticTravelMeters,VisualMotion.Weight,Figure);
        const auto& Base=SquadMemberBases[J];
        // Reuse the lead's clock/rig but offset each soldier's phase. Far impostors remain untouched.
        const FRotator Body(FMath::RadiansToDegrees(FieldGait?Pose.Roll:P.RollRadians),0,-FMath::RadiansToDegrees(FieldGait?Pose.Pitch:P.PitchRadians));
        const FVector Scale(SplitVisualScale);
        const FVector Hip=SplitVisualOffset+FVector(0,0,(FieldGait?ShilnaFootRig.HipZ:100.0*3.18*.26)*SplitVisualScale);
        const auto Leg=[&](double Sign,const FCShilnaFootMotion::LegPose& Foot){
            const FQuat Rotation(FVector::ForwardVector,FieldGait?Foot.Angle:Swing.AngleRadians*Sign);
            const double Height=SplitVisualScale*(FieldGait?Foot.Z:100.0*FMath::Max(0.0,Swing.LiftFactor*Sign));
            return FTransform(Rotation,Hip+Rotation.RotateVector(SplitVisualOffset-Hip)+FVector(0,0,Height),Scale);
        };
        const auto Upper=UnitMotion.Soldier(Figure,VisualMotion.Weight);
        const FRotator Brace(FMath::RadiansToDegrees(Upper.Roll),FMath::RadiansToDegrees(Upper.Yaw),-FMath::RadiansToDegrees(Upper.Pitch));
        const FVector Chest=Hip+(Brace.Quaternion()*Body.Quaternion()).RotateVector(SplitVisualOffset-Hip)+FVector(0.,-MotionSize*Upper.Back,
            MotionSize*Upper.Lift+(FieldGait?SplitVisualScale*Pose.Z:100.0*P.LiftMeters));
        Bodies.Add(FTransform(Brace.Quaternion()*Body.Quaternion(),Chest,Scale)*Base);
        Lefts.Add(Leg(-1.0,Pose.Left)*Base); Rights.Add(Leg(1.0,Pose.Right)*Base);
    }
    SquadArtBatches[1]->BatchUpdateInstancesTransforms(0,MakeArrayView(Bodies),false,true,true);
    SquadArtBatches[2]->BatchUpdateInstancesTransforms(0,MakeArrayView(Lefts),false,true,true);
    SquadArtBatches[3]->BatchUpdateInstancesTransforms(0,MakeArrayView(Rights),false,true,true);
}
