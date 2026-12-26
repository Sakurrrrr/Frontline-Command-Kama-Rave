#include "FCFullPortUnits.h"
#include "FCBoardWaypointReceipt.h"
#include "FCBoardPieceTurn.h"
#include "FCShilnaWater.h"
#include "FCAuthoredMap.h"
#include "FCLegacyHouseUE.h"
#include "FCShilnaDrivingTraffic.h"
#include "FCShilnaForestRules.h"
#include "FCCombatCatalog.h"
#include "FCShilnaBoardPace.h"
#include "FCOverview.h"
#include "Engine/World.h"
#include "Engine/OverlapResult.h"
#include "FCRustVisualResolver.h"
#include "FCRustFootPartsAliases.h"
#include "FCRustRotorPartsAliases.h"
#include "FCRustDecorativeWheels.h"
#include "FCShilnaWheelMotion.h"
#include "FCLocalSession.h"
#include "FCSoloSquadArt.h"
#include "FCShilnaFigureScale.h"
#include "GameFramework/PlayerController.h"
#include "UObject/Package.h"
#include "UObject/UObjectGlobals.h"
#include "Containers/StringConv.h"
#include "FCFullPortSkirmishAI.h"
#include "Components/SceneComponent.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
constexpr double ModelBaseBelowRoot=48.0;
double ShilnaModelScale(){return FCShilnaFigureScale::ForMap();}
constexpr double ShilnaReadableModelMultiplier=2.0;
constexpr double ShilnaGroundSampleDistanceCm=10.;
// Only artwork in the Shilna Plus field revision uses the real 236 / 8064 map ratio.
bool IsFieldWorld(const UWorld* W){return W&&(W->GetMapName().EndsWith(TEXT("ShilnaMatchPlus"))||W->GetMapName().EndsWith(TEXT("AtnyaMatch")));}
using FCRustVisualResolver::FieldMeshPath;
FCFullPortOrder::Point ToPoint(FVector2D P) { return {P.X,P.Y}; }
bool ShilnaPlusGroundOrders(const AFCFullPortUnit* Unit)
{
    const auto* Game=Cast<AFCOverviewGameMode>(Unit->GetOwner());
    if(!Game || !Game->UsesReadableShilnaUnits() || Game->IsShilnaRev2())return false;
    // The two airborne categories may still fly over water. All ground tokens obey the map.
    return FCShilnaWater::IsGroundMovementCard(Unit->GetBoardCardId());
}
bool UsesShilnaGroundVehiclePacing(const AFCFullPortUnit& Unit)
{
    const auto* Game=Cast<AFCOverviewGameMode>(Unit.GetOwner());
    if(!Game||!Game->UsesShilnaSourceCover()||Unit.GetNetMode()!=NM_Standalone||!Unit.HasAuthority())return false;
    const auto* Card=FCCombatCatalog::Find(FCCombatCatalog::StableCardId(Unit.GetBoardCardGroup(),Unit.GetBoardCardId()));
    return Card&&!Card->bAir&&FCShilnaGroundVehiclePacing::VehicleRole(Card->Role);
}
}
AFCFullPortUnit::AFCFullPortUnit()
{
    PrimaryActorTick.bCanEverTick=true;
    PrimaryActorTick.bStartWithTickEnabled=false;
    SetReplicates(false);
    CollisionRoot=CreateDefaultSubobject<USphereComponent>(TEXT("UnitFloorClearance"));
    CollisionRoot->InitSphereRadius(39.f);
    CollisionRoot->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    CollisionRoot->SetCollisionObjectType(ECC_Pawn);
    CollisionRoot->SetCollisionResponseToAllChannels(ECR_Ignore);
    CollisionRoot->SetCollisionResponseToChannel(ECC_WorldStatic,ECR_Block);
    CollisionRoot->SetGenerateOverlapEvents(false);
    SetRootComponent(CollisionRoot);
    TerrainPresentation=CreateDefaultSubobject<USceneComponent>(TEXT("TerrainPresentation"));
    TerrainPresentation->SetupAttachment(CollisionRoot);
    ModelScalePivot=CreateDefaultSubobject<USceneComponent>(TEXT("UnitModelScale"));
    ModelScalePivot->SetupAttachment(TerrainPresentation);
    Art=CreateDefaultSubobject<USceneComponent>(TEXT("ArtPivot"));
    Art->SetupAttachment(ModelScalePivot);
    Model=CreateDefaultSubobject<UStaticMeshComponent>(TEXT("UnitModel"));
    Model->SetupAttachment(Art);
    Model->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    LeftFoot=CreateDefaultSubobject<UStaticMeshComponent>(TEXT("RustFootLeftArt"));
    RightFoot=CreateDefaultSubobject<UStaticMeshComponent>(TEXT("RustFootRightArt"));
    RotorArt=CreateDefaultSubobject<UStaticMeshComponent>(TEXT("RustRotorVisual"));
    for(auto* Part:{LeftFoot.Get(),RightFoot.Get(),RotorArt.Get()})
    {
        Part->SetupAttachment(Art);
        Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Part->SetVisibility(false);
    }
    Ring=CreateDefaultSubobject<UStaticMeshComponent>(TEXT("UnitSelection"));
    Ring->SetupAttachment(TerrainPresentation);
    Ring->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Ring->SetCastShadow(false);
    Ring->SetRelativeLocation(FVector(0,0,-46));
    Ring->SetRelativeScale3D(FVector(1.18,1.18,.025));
    Ring->SetVisibility(false);
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Sphere(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Cylinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
    FallbackScout=Sphere.Object; FallbackGuard=Cube.Object; FallbackCarrier=Cylinder.Object;
    Ring->SetStaticMesh(Cylinder.Object);
}
FVector AFCFullPortUnit::GetSelectionAnchor() const
{
    if(bShilnaTerrainPresentation)
    {
        // Anchor both picking and the HUD to the visible lead model, not an unscaled height.
        if(Model && Model->GetStaticMesh() && Model->IsVisible())
            return Model->Bounds.Origin;
        return ModelScalePivot->GetComponentTransform().TransformPosition(FVector(0,0,55));
    }
    return GetActorLocation()+FVector(0,0,55);
}

void AFCFullPortUnit::ConfigureShilnaPresentation(double PlaneZ)
{
    bShilnaTerrainPresentation=true;
    if(FCAuthoredMap::Active()==FCAuthoredMap::Id::Atnya&&CollisionRoot)CollisionRoot->SetSphereRadius(39.f*FCAuthoredMap::Scale(),false);
    // Selection is a screen-space marker here. Do not retain a previously shown floor.
    Ring->SetVisibility(false);
    ShilnaPresentationPlaneZ=PlaneZ;
    if(ShilnaPlusGroundOrders(this)){
        const FVector At=GetActorLocation();FCFullPortOrder::Point Dry;
        if(!FCShilnaWater::CanStand({At.X,At.Y}) && FCShilnaWater::NearestDry({At.X,At.Y},Dry))
            SetActorLocation(FVector(Dry.X,Dry.Y,At.Z),false,nullptr,ETeleportType::TeleportPhysics);
    }
    const auto* Game=Cast<AFCOverviewGameMode>(GetOwner());
    const double DisplayScale=ShilnaModelScale()*(Game&&Game->UsesReadableShilnaUnits()?ShilnaReadableModelMultiplier:1.0);
    const double Clearance=GetActorLocation().Z-PlaneZ;
    // Scale all visible mesh layers around the terrain plane, not around the collision sphere.
    ModelScalePivot->SetRelativeLocation(FVector(0,0,-Clearance*(1.-DisplayScale)));
    ModelScalePivot->SetRelativeScale3D(FVector(DisplayScale));
    // Keep an unscaled tactical disc, but keep its thin geometry below the tiny model.
    Ring->SetRelativeLocation(FVector(0,0,.1-Clearance));
    Ring->SetRelativeScale3D(FVector(1.18,1.18,.0018));
    RefreshShilnaPresentation();
}

void AFCFullPortUnit::RefreshShilnaPresentation(bool bForce)
{
    if(!bShilnaTerrainPresentation)return;
    const FVector P=GetActorLocation();
    const FVector2D XY(P.X,P.Y);
    if(!bForce&&bShilnaGroundSampled&&
        FVector2D::DistSquared(XY,ShilnaLastGroundXY)<FMath::Square(ShilnaGroundSampleDistanceCm))return;
    if(const auto* Game=Cast<AFCOverviewGameMode>(GetOwner()))
    {
        double TerrainZ=0.;
        if(Game->SampleShilnaTerrain(XY.X,XY.Y,TerrainZ))
        {
            if(!bShilnaGroundSampled)
                UE_LOG(LogTemp,Display,TEXT("FRONTLINE_SHILNA_SCALED_UNIT_PRESENTATION unit=%d scale=%.9f ground_z=%.2f"),UnitId,ModelScalePivot->GetRelativeScale3D().X,TerrainZ);
            bShilnaGroundSampled=true;
            ShilnaLastGroundXY=XY;
            ShilnaGroundVisualOffset=TerrainZ-ShilnaPresentationPlaneZ;
            TerrainPresentation->SetRelativeLocation(FVector(0,0,ShilnaGroundVisualOffset));
        }
    }
}

void AFCFullPortUnit::Configure(int32 InId,EFCFullPortSide InSide,EFCFullPortRole InRole,UStaticMesh* ImportedMesh)
{
    UnitId=InId; Side=InSide; Role=InRole;
    DesiredVisualYaw=FMath::DegreesToRadians(Art->GetComponentRotation().Yaw);
    DriveHeadingRadians=DesiredVisualYaw;
    VisualMotion={DesiredVisualYaw,0.0};
    CosmeticTravelMeters=0.0;
    CosmeticClock=0.0;
    CosmeticGroundCard=INDEX_NONE;
    CosmeticFloatKind=INDEX_NONE;
    bCosmeticFootArt=false;
    ResetSplitVisualParts();
    const bool bCustom=IsValid(ImportedMesh);
    UStaticMesh* Mesh=bCustom ? ImportedMesh :
        (Role==EFCFullPortRole::Scout ? FallbackScout.Get() :
        Role==EFCFullPortRole::Guard ? FallbackGuard.Get() : FallbackCarrier.Get());
    if (Mesh)
    {
        const FVector Scale=bCustom ? FVector::OneVector :
            (Role==EFCFullPortRole::Scout ? FVector(.68,.68,.62) :
            Role==EFCFullPortRole::Guard ? FVector(.82,.82,.62) : FVector(.94,.72,.54));
        const double Bottom=Mesh->GetBoundingBox().Min.Z*Scale.Z;
        Model->SetStaticMesh(Mesh);
        Model->SetRelativeScale3D(Scale);
        Model->SetRelativeLocation(FVector(0,0,-ModelBaseBelowRoot-Bottom));
    }
    RingColor=Ring->CreateDynamicMaterialInstance(0);
    if(RingColor)
    {
        bool bAmber=false,bTeal=false;
        FFCFullPortSkirmishAI::ResolvePresence(this,Side==EFCFullPortSide::Player,Side==EFCFullPortSide::Opponent,bAmber,bTeal);
        const FLinearColor Tint=bAmber?FLinearColor(1.f,.52f,.19f):FLinearColor(.09f,.95f,.65f);
        RingColor->SetVectorParameterValue(TEXT("Color"),Tint);
        RingColor->SetVectorParameterValue(TEXT("BaseColor"),Tint);
    }
}
bool AFCFullPortUnit::ApplyRustUnitAppearance(int32 Group,int32 LocalCard)
{
    return GetWorld()&&GetNetMode()==NM_Standalone&&BindRustVisualRig(Group,LocalCard);
}
bool AFCFullPortUnit::BindRustVisualRig(int32 Group,int32 LocalCard)
{
    if(!Model||!GetWorld())return false;
    const bool bField=bShilnaTerrainPresentation&&IsFieldWorld(GetWorld());
    const auto Resolved=FCRustVisualResolver::Load(Group,LocalCard,bField);
    const int32 Slot=Resolved.Slot;
    const bool bBuiltin=Resolved.bBuiltin,bRemeshed=Resolved.bFieldRemesh;
    const FString& Path=Resolved.Path;
    UStaticMesh* Mesh=Resolved.Mesh;
    if(!Mesh)
    {
        // Missing art is an explicit state: never retain the previous card's mesh/parts.
        ResetSplitVisualParts();Model->SetStaticMesh(nullptr);RustVisualPath.Reset();
        Model->SetRelativeLocation(FVector::ZeroVector);
        CosmeticGroundCard=CosmeticFloatKind=INDEX_NONE;bCosmeticFootArt=false;
        UE_LOG(LogTemp,Warning,TEXT("FRONTLINE_MODEL_MISSING group=%d local=%d slot=%d path=%s"),Group,LocalCard,Slot,*Path);
        return false;
    }
    LocalCard=FCExpanded::Art(LocalCard); // rig only, gameplay keeps its own ID
    const FBox Bounds=Mesh->GetBoundingBox();
    const auto Extent=Bounds.GetSize();
    const double Largest=FMath::Max3(Extent.X,Extent.Y,Extent.Z);
    ResetSplitVisualParts();
    // Keep an unchanged command/collision root; display geometry is uniformly scaled for the existing abstract board.
    // Source art is in life-size centimetres. Match scenery's single map scale, not the
    // conventional board-token clamp AND the scaled map. Includes every other reserve card.
    const double Pivot=ModelScalePivot->GetRelativeScale3D().X;
    const double StockScale=bField?ShilnaModelScale()/FMath::Max(Pivot,1.e-6):
        FMath::Clamp(Largest*0.20,62.0,215.0)/Largest
        *(FCSoloSquadArt::Count(Group,LocalCard)>0?FCSoloSquadArt::FigureScale:1.0);
    // Visual size only: the exact Plus truck is smaller, but its original
    // unshrunk placement clearance is pinned separately from rendered bounds.
    const bool bSmallerShilnaTruck=bField&&Group==0&&LocalCard==15&&
        GetWorld()->GetOutermost()->GetName()==TEXT("/Game/Frontline/Maps/FullPort/ShilnaMatchPlus");
    const double Scale=StockScale*(bSmallerShilnaTruck?.90:1.);
    const auto Center=Bounds.GetCenter();
    Model->SetStaticMesh(Mesh);
    Model->SetRelativeScale3D(FVector(Scale));
    const double BaseClearance=bField?(GetActorLocation().Z-ShilnaPresentationPlaneZ):ModelBaseBelowRoot;
    const auto CenterOnGround=[&](double S)
    {
        return FVector(-Center.X*S,-Center.Y*S,-BaseClearance-Bounds.Min.Z*S);
    };
    Model->SetRelativeLocation(CenterOnGround(Scale));
    if(bSmallerShilnaTruck)
        UnshrunkDeploymentBody=FTransform(Model->GetRelativeTransform().GetRotation(),CenterOnGround(StockScale),FVector(StockScale));
    RustVisualPath=Path;
    // In the original 48-card visual groups k = local model modulo 24 / 3.
    // Only the confirmed ground-body art classes use road bounce; foot and airborne art do not.
    const int32 VisualKind=LocalCard>=0&&LocalCard<48?(LocalCard%24)/3:INDEX_NONE;
    CosmeticGroundCard=VisualKind>=0&&VisualKind<6&&VisualKind!=1?LocalCard:INDEX_NONE;
    bCosmeticFootArt=VisualKind==1;
    CosmeticFloatKind=VisualKind==6||VisualKind==7?VisualKind:INDEX_NONE;
    Art->SetRelativeLocation(FVector::ZeroVector);
    SplitVisualOffset=Model->GetRelativeLocation();
    SplitVisualScale=Scale;
    bShilnaFieldVehicle=bField&&(CosmeticGroundCard!=INDEX_NONE||LocalCard==48||FCRustDecorativeWheels::Find(Group,LocalCard));
    if(bShilnaFieldVehicle)
        ShilnaDriveLength=Extent.Y*StockScale*ModelScalePivot->GetComponentScale().Z;
    if(bCosmeticFootArt)ApplyNativeFootParts(Group,LocalCard,Bounds);
    else if(!ApplyNativeRotorParts(Group,LocalCard,Bounds)
        &&(!bShilnaFieldVehicle||bBuiltin||!bRemeshed||!ApplyShilnaVehicleParts(Slot,Bounds)))
        ApplyNativeDecorativeWheels(Group,LocalCard,Bounds);
    if(bShilnaFieldVehicle)AdvanceVisualFacing(0.f,false);
    if(bCosmeticFootArt)BuildSquadArt(FCSoloSquadArt::Count(Group,LocalCard),Mesh,Bounds);
    if(bField)
    {
        static const TCHAR* PaintPath=TEXT("/Game/Frontline/ShilnaFieldRevision/Units/M_SR_FieldPaint.M_SR_FieldPaint");
        if(UMaterialInterface* Paint=LoadObject<UMaterialInterface>(nullptr,PaintPath))
        {
            // Old assets already carry authored vertex paint; bind it on ALL body, leg, and squad batches.
            TInlineComponentArray<UStaticMeshComponent*> Pieces(this);
            for(auto* Piece:Pieces)if(Piece&&Piece!=Ring.Get()&&Piece->GetStaticMesh())Piece->SetMaterial(0,Paint);
        }
        const FVector Cm=Extent*Pivot*Scale;
        UE_LOG(LogTemp,Display,TEXT("FRONTLINE_FIELD_UNIT token=%d card=%d slot=%d remeshed=%d display_cm=(%.3f,%.3f,%.3f) source_to_map=%.8f foot_split=%d rotor_split=%d mesh=%s"),UnitId,LocalCard,Slot,bRemeshed?1:0,Cm.X,Cm.Y,Cm.Z,Pivot*Scale,bRustFootPartsLoaded?1:0,bRustRotorPartsLoaded?1:0,*Path);
    }
    if(CosmeticFloatKind!=INDEX_NONE)SetActorTickEnabled(true);
    UE_LOG(LogTemp,Display,TEXT("FRONTLINE_RUST_UNIT_VISUAL_BOUND token=%d group=%d local=%d slot=%d"),
        GetUnitId(),Group,LocalCard,Slot);
    return true;
}
FTransform AFCFullPortUnit::GetDeploymentMeshTransform(const UStaticMeshComponent& Component) const
{
    // Match old CalcBounds, including the live parent transform. Do not feed
    // this reference into mouse/render bounds, animation, or swept collision.
    if(&Component==Model.Get()&&UnshrunkDeploymentBody.IsSet())
        if(const auto* Parent=Component.GetAttachParent())
            return UnshrunkDeploymentBody.GetValue()*Parent->GetComponentTransform();
    return Component.GetComponentTransform();
}
#include "FCShilnaVehicleParts.inl"

void AFCFullPortUnit::ResetSplitVisualParts()
{
    UnshrunkDeploymentBody.Reset();
    ResetShilnaVehicleArt();
    bRustFootPartsLoaded=false;
    ShilnaFootRig={};ShilnaFootClock.Reset(CosmeticTravelMeters*100.);
    bRustRotorPartsLoaded=false;
    RotorPhaseRadians=0.0;
    ClearSquadArt();
    for(UStaticMeshComponent* Wheel:DecorativeWheels)if(IsValid(Wheel))Wheel->DestroyComponent();
    DecorativeWheels.Reset();
    DecorativeCombinedMesh=nullptr;DecorativeBodyMesh=nullptr;bDetailedWheels=true;
    DecorativeWheelRadiusCm=0.;bWorldScaledShilnaWheels=false;FieldWheelLastTravelCm=CosmeticTravelMeters*100.;
    Model->SetRelativeRotation(FRotator::ZeroRotator);
    for(auto* Part:{LeftFoot.Get(),RightFoot.Get(),RotorArt.Get()})
    {
        Part->SetVisibility(false);
        Part->SetStaticMesh(nullptr);
        Part->SetRelativeRotation(FRotator::ZeroRotator);
    }
}
bool AFCFullPortUnit::ApplyNativeFootParts(int32 Group,int32 Local,const FBox& FullBounds)
{
    const auto* Parts=FCRustFootParts::Find(Group,Local);
    if(!Parts)return false;
    const auto Load=[](std::string_view Key)
    {
        const FUTF8ToTCHAR Text(Key.data(),static_cast<int32>(Key.size()));
        const FString Name(Text.Length(),Text.Get());
        const FString Path=FString::Printf(TEXT("/Game/Frontline/Units/RustFootParts/%s/%s/StaticMeshes/%s.%s"),
            *Name,*Name,*Name,*Name);
        return LoadObject<UStaticMesh>(nullptr,*Path);
    };
    const int32 Slot=FCRustUnitVisual::KnownSource(Group,Local);
    const bool Field=RustVisualPath.StartsWith(TEXT("/Game/Frontline/ShilnaFieldRevision/Units/"));
    auto* Torso=Field?LoadObject<UStaticMesh>(nullptr,*FieldMeshPath(Slot,false,TEXT("_Body"))):Load(Parts->Body);
    auto* Left=Field?LoadObject<UStaticMesh>(nullptr,*FieldMeshPath(Slot,false,TEXT("_LeftLeg"))):Load(Parts->Left);
    auto* Right=Field?LoadObject<UStaticMesh>(nullptr,*FieldMeshPath(Slot,false,TEXT("_RightLeg"))):Load(Parts->Right);
    if(!IsValid(Torso)||!IsValid(Left)||!IsValid(Right))return false;
    FBox Union=Torso->GetBoundingBox();
    Union+=Left->GetBoundingBox();
    Union+=Right->GetBoundingBox();
    if(!Union.IsValid||FVector::DistSquared(Union.Min,FullBounds.Min)>1.f||
       FVector::DistSquared(Union.Max,FullBounds.Max)>1.f)return false;
    Model->SetStaticMesh(Torso);
    LeftFoot->SetStaticMesh(Left);
    RightFoot->SetStaticMesh(Right);
    for(auto* Part:{LeftFoot.Get(),RightFoot.Get()})
    {
        Part->SetRelativeLocation(SplitVisualOffset);
        Part->SetRelativeScale3D(FVector(SplitVisualScale));
        Part->SetVisibility(true);
    }
    bRustFootPartsLoaded=true;
    if(bShilnaTerrainPresentation && IsFieldWorld(GetWorld()))
    {
        const FBox L=Left->GetBoundingBox(),R=Right->GetBoundingBox();
        const auto Support=[](const FBox& B){return FCShilnaFootMotion::Foot{B.Min.X,B.Max.X,B.Min.Z};};
        const double H=FullBounds.GetSize().Z;
        ShilnaFootRig={.5*(L.Max.Z+R.Max.Z),H,H*SplitVisualScale*ModelScalePivot->GetComponentScale().Z,Support(L),Support(R)};
        ShilnaFootClock.Reset(CosmeticTravelMeters*100.);
    }
    SetActorTickEnabled(true);
    return true;
}
bool AFCFullPortUnit::ApplyNativeRotorParts(int32 Group,int32 Local,const FBox& FullBounds)
{
    const auto* Parts=FCRustRotorParts::Find(Group,Local);
    if(!Parts)return false;
    const auto Load=[](std::string_view Key)
    {
        const FUTF8ToTCHAR Text(Key.data(),static_cast<int32>(Key.size()));
        const FString Name(Text.Length(),Text.Get());
        const FString Path=FString::Printf(TEXT("/Game/Frontline/Units/RustRotorParts/%s/%s/StaticMeshes/%s.%s"),
            *Name,*Name,*Name,*Name);
        return LoadObject<UStaticMesh>(nullptr,*Path);
    };
    const int32 Slot=FCRustUnitVisual::KnownSource(Group,Local);
    const bool Field=RustVisualPath.StartsWith(TEXT("/Game/Frontline/ShilnaFieldRevision/Units/"));
    auto* AirBody=Field?LoadObject<UStaticMesh>(nullptr,*FieldMeshPath(Slot,false,TEXT("_Body"))):Load(Parts->Body);
    auto* Rotor=Field?LoadObject<UStaticMesh>(nullptr,*FieldMeshPath(Slot,false,TEXT("_Rotor"))):Load(Parts->Rotor);
    if(!IsValid(AirBody)||!IsValid(Rotor))return false;
    FBox Union=AirBody->GetBoundingBox();
    Union+=Rotor->GetBoundingBox();
    if(!Union.IsValid||FVector::DistSquared(Union.Min,FullBounds.Min)>1.f||
       FVector::DistSquared(Union.Max,FullBounds.Max)>1.f)return false;
    Model->SetStaticMesh(AirBody);
    RotorArt->SetStaticMesh(Rotor);
    RotorArt->SetRelativeLocation(SplitVisualOffset);
    RotorArt->SetRelativeScale3D(FVector(SplitVisualScale));
    RotorArt->SetVisibility(true);
    bRustRotorPartsLoaded=true;
    SetActorTickEnabled(true);
    return true;
}
bool AFCFullPortUnit::ApplyNativeDecorativeWheels(int32 Group,int32 Local,const FBox& FullBounds)
{
    const auto* Row=FCRustDecorativeWheels::Find(Group,Local);
    if(!Row||Row->Axis<0||Row->Axis>2||Row->Count<4||Row->Count>6||!GetWorld())return false;
    auto* Body=LoadObject<UStaticMesh>(nullptr,Row->Body);
    auto* Wheel=LoadObject<UStaticMesh>(nullptr,Row->Wheel);
    if(!IsValid(Body)||!IsValid(Wheel))return false;
    const FBox Rim=Wheel->GetBoundingBox();
    FBox Union=Body->GetBoundingBox();
    for(int32 I=0;I<Row->Count;++I){
        const auto& P=Row->Points[I];const FVector Center(P.X,P.Y,P.Z);
        if(!FMath::IsFinite(P.Scale)||P.Scale<=0.||Center.ContainsNaN())return false;
        Union+=FBox(Center+Rim.Min*P.Scale,Center+Rim.Max*P.Scale);
    }
    if(!Union.IsValid||(Union.Min-FullBounds.Min).GetAbsMax()>.7||(Union.Max-FullBounds.Max).GetAbsMax()>.7)return false;
    const FVector Extent=Rim.GetExtent();
    const double Radius=FMath::Max(Extent[(Row->Axis+1)%3],Extent[(Row->Axis+2)%3])*Row->Points[0].Scale*SplitVisualScale;
    if(!FMath::IsFinite(Radius)||Radius<1.)return false;
    for(int32 I=0;I<Row->Count;++I){
        const auto& P=Row->Points[I];
        auto* C=NewObject<UStaticMeshComponent>(this,MakeUniqueObjectName(this,UStaticMeshComponent::StaticClass(),FName(TEXT("RustDecorativeWheel"))));
        C->SetupAttachment(Art);
        C->SetMobility(EComponentMobility::Movable);
        C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        C->SetGenerateOverlapEvents(false);
        C->SetCanEverAffectNavigation(false);
        C->ComponentTags.Add(FName(TEXT("Frontline.DecorativeWheel")));
        C->SetStaticMesh(Wheel);
        C->SetRelativeLocation(SplitVisualOffset+FVector(P.X,P.Y,P.Z)*SplitVisualScale);
        C->SetRelativeScale3D(FVector(SplitVisualScale*P.Scale));
        AddInstanceComponent(C);
        C->RegisterComponent();
        DecorativeWheels.Add(C);
    }
    DecorativeCombinedMesh=Model->GetStaticMesh();
    DecorativeBodyMesh=Body;
    Model->SetStaticMesh(Body);
    DecorativeWheelRadiusCm=Radius;
    DecorativeWheelAxis=Row->Axis;
    DecorativeWheelSpin=Row->SpinSign;
    bWorldScaledShilnaWheels=bShilnaTerrainPresentation&&IsFieldWorld(GetWorld());
    FieldWheelLastTravelCm=CosmeticTravelMeters*100.;
    return true;
}
void AFCFullPortUnit::ApplyDecorativeDetailFromView(double Distance,bool bReduced)
{
    SetSquadDetail(Distance,bReduced);
    ApplyShilnaVehicleDetail(Distance,bReduced);
    if(!DecorativeCombinedMesh||!DecorativeBodyMesh||DecorativeWheels.IsEmpty())return;
    const double Radius=DecorativeCombinedMesh->GetBounds().SphereRadius*SplitVisualScale;
    const bool Detail=FCRustCosmeticMotion::KeepDetailedWheelArt(Radius,Distance,bDetailedWheels,bReduced);
    if(Detail==bDetailedWheels)return;
    bDetailedWheels=Detail;
    Model->SetStaticMesh(Detail?DecorativeBodyMesh.Get():DecorativeCombinedMesh.Get());
    for(UStaticMeshComponent* Part:DecorativeWheels)if(IsValid(Part))Part->SetVisibility(Detail);
    if(Detail)AdvanceDecorativeWheels();
}
void AFCFullPortUnit::AdvanceDecorativeWheels()
{
    if(DecorativeWheels.IsEmpty()||DecorativeWheelRadiusCm<=0.)return;
    if(!bDetailedWheels)return;
    FVector Axis=FVector::ZeroVector; Axis[DecorativeWheelAxis]=1.;
    if(bWorldScaledShilnaWheels)
    {
        // Use the actually swept XY from movement's capped substeps (<=.125 s); never
        // integrate requested velocity or wall-clock time, and never modify the root or wheel position.
        const double Distance=FCShilnaWheelMotion::TravelStep(CosmeticTravelMeters*100.,FieldWheelLastTravelCm);
        if(Distance<=0.)return;
        const int32 U=(DecorativeWheelAxis+1)%3,V=(DecorativeWheelAxis+2)%3;
        const auto Vec=[](FVector Q){return FCShilnaWheelMotion::V{Q.X,Q.Y,Q.Z};};
        for(UStaticMeshComponent* Part:DecorativeWheels)
        {
            if(!IsValid(Part)||!Part->GetStaticMesh())continue;
            const FVector E=Part->GetStaticMesh()->GetBoundingBox().GetExtent();
            FVector A=FVector::ZeroVector,B=FVector::ZeroVector;A[U]=E[U];B[V]=E[V];
            const FTransform& World=Part->GetComponentTransform();
            const double R=FCShilnaWheelMotion::Radius(Vec(World.TransformVector(Axis)),Vec(World.TransformVector(A)),Vec(World.TransformVector(B)));
            const double Turn=FCShilnaWheelMotion::Spin(Distance,R,DecorativeWheelSpin);
            if(Turn!=0.)Part->SetRelativeRotation((Part->GetRelativeRotation().Quaternion()*FQuat(Axis,Turn)).GetNormalized());
        }
        return;
    }
    const double Radians=FMath::Fmod(DecorativeWheelSpin*CosmeticTravelMeters*100./DecorativeWheelRadiusCm,2.*UE_PI);
    const FQuat PaintRotation(Axis,Radians);
    for(UStaticMeshComponent* Part:DecorativeWheels)if(IsValid(Part))Part->SetRelativeRotation(PaintRotation);
}

bool AFCFullPortUnit::IssueMove(FVector2D Target,FCFullPortOrder::Pace Pace,bool bAppend,FCFullPortOrder::Bounds Bounds,const FCFullPortOrder::Point* FormationCenter,const std::function<bool(FCFullPortOrder::Point)>& Free)
{
    FCAuthoredMap::Scoped MapScope(GetWorld()&&GetWorld()->GetMapName().EndsWith(TEXT("AtnyaMatch"))?FCAuthoredMap::Id::Atnya:FCAuthoredMap::Id::Shilna);
    if(const auto* Game=Cast<AFCOverviewGameMode>(GetOwner());Game&&!Game->AllowsSoloBoardOrders())return false;
    if(bShilnaTerrainPresentation && ShilnaPlusGroundOrders(this)){
        const FVector At=GetActorLocation();
        const bool Vehicle=UsesShilnaGroundVehiclePacing(*this);
        const double R=Vehicle?FCShilnaDrivingRecovery::Clearance():FCShilnaDrivingRecovery::FootClearance();
        const bool Ok=FormationCenter?FCShilnaWater::IssueFormation(Moves,{At.X,At.Y},ToPoint(Target),*FormationCenter,Pace,bAppend,Bounds,R,Free)
            :FCShilnaWater::Issue(Moves,{At.X,At.Y},ToPoint(Target),Pace,bAppend,Bounds,R);
        if(!Ok)return false;
        // Match the miniature board corridor rather than the old life-size Pawn sphere.
        // Authored terrain/walls are checked above; the sweep still blocks external geometry.
        if(Vehicle&&CollisionRoot)CollisionRoot->SetSphereRadius(static_cast<float>(R),false);
    }else if(const auto* G=FCLegacyHouseRoute::ForGround(GetWorld(),GetBoardCardId())){
        const FVector At=GetActorLocation();
        if(!G->IssueRoute(Moves,{At.X,At.Y},ToPoint(Target),Pace,bAppend,Bounds))return false;
    }else if(!FCFullPortOrder::Issue(Moves,ToPoint(Target),Pace,bAppend,Bounds))return false;
    if(!bIssuingBoardCombatApproach)CancelBoardCombatFocus(false);
    bBlocked=false;DriveBounds=Bounds;DriveRecovery.Reset();DriveConvoyWait=DriveTrafficRetry=DriveTrafficLook=DriveTrafficFollow=0.;
    SetActorTickEnabled(true);
    return true;
}
void AFCFullPortUnit::Halt()
{
    Moves.Clear();bBlocked=false;DriveRecovery.Reset();DriveTrafficRetry=0.;ShilnaGroundVehicleRamp.Reset();
    SetActorTickEnabled(HasAmbientArtMotion()||HasVisualSettle());
}
bool AFCFullPortUnit::HasVisualSettle() const
{
    const double Delta=DesiredVisualYaw-VisualMotion.YawRadians;
    return VisualMotion.Weight>.005 || FMath::Abs(FMath::Atan2(FMath::Sin(Delta),FMath::Cos(Delta)))>.001
        || (bShilnaFieldVehicle&&(ShilnaDrive.Active()||ShilnaSwivel.Active));
}
void AFCFullPortUnit::AdvanceVisualFacing(float Dt,bool bMoving,bool bPaceVehicle)
{
    const double Frame=FMath::Clamp(static_cast<double>(Dt),0.0,.125);
    CosmeticClock+=Frame;
    if(ShilnaFootRig.Valid())ShilnaFootClock.Step(CosmeticTravelMeters*100.,ShilnaFootRig.WorldHeight,Frame,bMoving);
    VisualMotion.Step(DesiredVisualYaw,bMoving,Frame);
    if(bPaceVehicle)VisualMotion.YawRadians=DriveHeadingRadians; // Already rate-limited by the simulation.
    const bool bSettled=!bMoving&&!HasVisualSettle();
    if(bSettled)VisualMotion={DesiredVisualYaw,0.0};
    // Separate native foot pieces breathe at rest; fallback meshes settle without an idle loop.
    FCRustCosmeticMotion::Pose Visual;
    if(!bShilnaFieldVehicle&&!bSettled&&CosmeticGroundCard!=INDEX_NONE)
        Visual=FCRustCosmeticMotion::GroundBody(CosmeticTravelMeters,VisualMotion.Weight,CosmeticGroundCard);
    else if(bCosmeticFootArt&&!ShilnaFootRig.Valid()&&(!bSettled||bRustFootPartsLoaded))
        Visual=FCRustCosmeticMotion::FootTorso(CosmeticTravelMeters,CosmeticClock,VisualMotion.Weight,UnitId%8);
    if(bShilnaFieldVehicle)
    {
        const auto P=ShilnaDrive.Step(CosmeticTravelMeters*100.,VisualMotion.YawRadians,Frame,ShilnaDriveLength,bMoving);
        const FQuat Chassis(FRotator(FMath::RadiansToDegrees(P.Pitch),FMath::RadiansToDegrees(VisualMotion.YawRadians),FMath::RadiansToDegrees(P.Roll)));
        // Source parity glTF faces +Z; Unreal Interchange maps that to native +Y.
        Art->SetWorldRotation((Chassis*FQuat(FVector::UpVector,-UE_PI*.5)).GetNormalized());
        Art->SetRelativeLocation(FVector(0,0,P.LiftCm));
        AdvanceShilnaVehicleWheels(P);
        AdvanceShilnaSwivel(Frame);
    }
    else if(bRustFootPartsLoaded)
    {
        Art->SetWorldRotation(FRotator(0,FMath::RadiansToDegrees(VisualMotion.YawRadians),0));
        Art->SetRelativeLocation(FVector::ZeroVector);
        const bool FieldGait=ShilnaFootRig.Valid();
        const auto P=FieldGait?FCShilnaFootMotion::Sample(ShilnaFootClock,ShilnaFootRig,CosmeticClock,VisualMotion.Weight,UnitId%8):FCShilnaFootMotion::Pose{};
        Model->SetRelativeLocation(SplitVisualOffset+FVector(0,0,FieldGait?SplitVisualScale*P.Z:100.0*Visual.LiftMeters));
        Model->SetRelativeRotation(FRotator(FMath::RadiansToDegrees(FieldGait?P.Pitch:Visual.PitchRadians),0,FMath::RadiansToDegrees(FieldGait?P.Roll:Visual.RollRadians)));
        const auto Swing=FieldGait?FCRustCosmeticMotion::StridePose{}:FCRustCosmeticMotion::FootStride(CosmeticTravelMeters,VisualMotion.Weight,UnitId%8);
        const FVector Hip=SplitVisualOffset+FVector(0,0,(FieldGait?ShilnaFootRig.HipZ:100.0*3.18*.26)*SplitVisualScale);
        const auto PoseLeg=[&](UStaticMeshComponent* Part,double Sign,const FCShilnaFootMotion::LegPose& Leg)
        {
            const FRotator Rotation(FMath::RadiansToDegrees(FieldGait?Leg.Angle:Swing.AngleRadians*Sign),0,0);
            const double Height=SplitVisualScale*(FieldGait?Leg.Z:100.0*FMath::Max(0.0,Swing.LiftFactor*Sign));
            Part->SetRelativeLocation(Hip+Rotation.RotateVector(SplitVisualOffset-Hip)+FVector(0,0,Height));
            Part->SetRelativeRotation(Rotation);
        };
        PoseLeg(LeftFoot.Get(),-1.0,P.Left);
        PoseLeg(RightFoot.Get(),1.0,P.Right);
    }
    else
    {
        Art->SetWorldRotation(FRotator(FMath::RadiansToDegrees(Visual.PitchRadians),
            FMath::RadiansToDegrees(VisualMotion.YawRadians),FMath::RadiansToDegrees(Visual.RollRadians)));
        const double Float=FCRustCosmeticMotion::DisplayFloat(CosmeticClock,SplitVisualScale,CosmeticFloatKind);
        Art->SetRelativeLocation(FVector(0,0,100.0*(Visual.LiftMeters+Float)));
    }
    if(bRustRotorPartsLoaded)
    {
        constexpr double TwoPi=6.283185307179586;
        RotorPhaseRadians=FMath::Fmod(RotorPhaseRadians+19.0*Frame,TwoPi);
        RotorArt->SetRelativeRotation(FRotator(0,-FMath::RadiansToDegrees(RotorPhaseRadians),0));
    }
    if(CosmeticSquadCount>0)UpdateSquadPose(Frame);
    AdvanceDecorativeWheels();
}
void AFCFullPortUnit::SetSelected(bool bValue)
{
    bSelected=bValue;
    // The full-size opaque token base spans several houses on the miniature board.
    // Leave the terrain unchanged; DrawOrdersHUD supplies a hollow screen-space cue.
    Ring->SetVisibility(bValue && !bShilnaTerrainPresentation);
}
void AFCFullPortUnit::Tick(float Dt)
{
    FCAuthoredMap::Scoped MapScope(GetWorld()&&GetWorld()->GetMapName().EndsWith(TEXT("AtnyaMatch"))?FCAuthoredMap::Id::Atnya:FCAuthoredMap::Id::Shilna);
    Super::Tick(Dt);
    if(bSimulationPaused)return;
    const auto* World=GetWorld();
    const auto* Game=World&&World->GetNetMode()==NM_Standalone ? World->GetAuthGameMode<AFCOverviewGameMode>() : nullptr;
    if(Game&&Game->CanCycleSoloSpeed())
    {
        FCSoloSpeed::MovementSteps(Game->SoloSeconds(Dt),[this](float Slice){AdvanceUnitStep(Slice);});
        return;
    }
    AdvanceUnitStep(Dt);
}
void AFCFullPortUnit::AdvanceUnitStep(float Dt)
{
    const bool bPaceVehicle=UsesShilnaGroundVehiclePacing(*this);
    if(!bPaceVehicle||!Moves.Count||bBlocked||!FMath::IsFinite(Dt)||Dt<=0.f)
    {
        AdvanceUnitSlice(Dt,bPaceVehicle);
        return;
    }
    // Smaller time steps sample the unchanged 25cm gameplay canopy cells on the swept vehicle position.
    // Split only the exact standalone Shilna vehicle branch, never the existing infantry/air paths.
    const double Seconds=FMath::Min(static_cast<double>(Dt),.125);
    const int32 Slices=FMath::Clamp(FMath::CeilToInt(Seconds/FCShilnaGroundVehiclePacing::SliceSeconds),1,5);
    const float Slice=static_cast<float>(Seconds/Slices);
    for(int32 I=0;I<Slices;++I)
    {
        AdvanceUnitSlice(Slice,true);
        if(bBlocked||!IsActorTickEnabled())break;
    }
}
void AFCFullPortUnit::AdvanceUnitSlice(float Dt,bool bPaceVehicle)
{
    if(!Moves.Count||bBlocked)
    {
        ShilnaGroundVehicleRamp.Reset();
        AdvanceVisualFacing(Dt,false,bPaceVehicle);
        if(!HasAmbientArtMotion()&&!HasVisualSettle())SetActorTickEnabled(false);
        return;
    }
    const bool Ground=bShilnaTerrainPresentation&&ShilnaPlusGroundOrders(this);
    const double Clear=bPaceVehicle?FCShilnaDrivingRecovery::Clearance():FCShilnaDrivingRecovery::FootClearance();
    const auto Block=[&](){
        ShilnaGroundVehicleRamp.Reset();
        if(Ground){DriveRecovery.Block();bBlocked=DriveRecovery.Exhausted();}
        else bBlocked=true;
        SetActorTickEnabled(!bBlocked||HasAmbientArtMotion()||HasVisualSettle());
    };
    if(DriveRecovery.Waiting()){
        if(DriveRecovery.Poll(Dt)){
            const FVector At=GetActorLocation();
            const auto Segment=[&](FCFullPortOrder::Point A,FCFullPortOrder::Point B){
                auto* World=GetWorld();if(!World||!CollisionRoot)return false;
                const auto D=FCFullPortOrder::Sub(B,A);const double L=FCFullPortOrder::Length(D);
                if(L<=.001)return true;
                const FCollisionQueryParams Params(SCENE_QUERY_STAT(ShilnaDriveRecovery),false,this);
                return !World->SweepTestByChannel(FVector(A.X,A.Y,At.Z),FVector(B.X,B.Y,At.Z),
                    FQuat::Identity,ECC_Pawn,FCollisionShape::MakeSphere(CollisionRoot->GetScaledSphereRadius()),
                    Params,FCollisionResponseParams(CollisionRoot->GetCollisionResponseToChannels()));
            };
            if(!FCShilnaWater::Repair(Moves,{At.X,At.Y},DriveBounds,Clear,Segment))Block();
        }
        AdvanceVisualFacing(Dt,false,bPaceVehicle);return;
    }
    const FVector Old=GetActorLocation();
    FCFullPortOrder::Queue Candidate=Moves;
    FCFullPortOrder::Point P;
    const double Seconds=FMath::Min(static_cast<double>(Dt),.125);
    // Scope the new board balance to the miniature offline match; online play owns its own timing.
    const auto* PaceRules=Cast<AFCOverviewGameMode>(GetOwner());
    const bool bUseBoardPace=PaceRules && PaceRules->UsesShilnaSourceCover() && GetNetMode()==NM_Standalone && HasAuthority();
    double BaseSpeed=bUseBoardPace?FCShilnaBoardPace::Cruise(GetBoardCardGroup(),GetBoardCardId()):FCShilnaBoardPace::LegacyCruise;
    if(bPaceVehicle&&Seconds>0.)
    {
        const double WantedYaw=FCBoardPieceTurn::Aim(Candidate,Old.X,Old.Y,DriveHeadingRadians,false);
        const auto Turn=FCBoardPieceTurn::Solve(DriveHeadingRadians,WantedYaw,Seconds);
        DriveHeadingRadians=Turn.Heading;
        DesiredVisualYaw=DriveHeadingRadians;
        // A sharp re-order rotates in place first; it is not a blocked path and must not consume a waypoint.
        if(Turn.TravelScale<=0.){ShilnaGroundVehicleRamp.Reset();AdvanceVisualFacing(Dt,false,true);return;}
        const bool bWooded=FCShilnaForestRules::ForestAt(Old.X,Old.Y);
        BaseSpeed*=ShilnaGroundVehicleRamp.Average(Seconds)*FCShilnaGroundVehiclePacing::Surface(bWooded)*Turn.TravelScale;
    }
    if(bShilnaTerrainPresentation && ShilnaPlusGroundOrders(this)){
        if(!FCShilnaWater::Advance(Candidate,{Old.X,Old.Y},Seconds,BaseSpeed,P,Clear)){
            Block();return;
        }
    }else if(const auto* G=FCLegacyHouseRoute::ForGround(GetWorld(),GetBoardCardId())){
        P=G->Step(Candidate,{Old.X,Old.Y},Seconds,BaseSpeed);
    }else P=FCFullPortOrder::Advance(Candidate,{Old.X,Old.Y},Seconds,BaseSpeed);
    const FVector Next(P.X,P.Y,Old.Z);
    if(bPaceVehicle){
        using namespace FCShilnaDrivingTraffic;
        const auto ClearLane=[&](Point A,Point B,int Direction){
            auto* W=GetWorld();if(!W)return false;
            const double Sep=Spacing();
            const double GapX=std::abs(B.X-A.X)*.5+Sep,GapY=std::abs(B.Y-A.Y)*.5+Sep;
            TArray<FOverlapResult> Nearby;
            const FCollisionQueryParams Query(SCENE_QUERY_STAT(ShilnaDriveTraffic),false,this);
            W->OverlapMultiByObjectType(Nearby,FVector((A.X+B.X)*.5,(A.Y+B.Y)*.5,Old.Z),
                FQuat::Identity,FCollisionObjectQueryParams(ECC_Pawn),FCollisionShape::MakeBox(FVector(GapX,GapY,80.)),Query);
            for(const auto& Hit:Nearby)if(auto* U=Cast<AFCFullPortUnit>(Hit.GetActor())){
                if(U==this||U->IsHidden()||U->IsActorBeingDestroyed()||!UsesShilnaGroundVehiclePacing(*U))continue;
                const auto Location=U->GetActorLocation();
                if(Blocks(A,B,{Location.X,Location.Y})&&(Direction==0||(Direction<0?Opposing(Sub(B,A),{Location.X,Location.Y},U->Moves):Following(Sub(B,A),{Location.X,Location.Y},U->Moves))))return false;
            }
            return true;
        };
        const auto Free=[&](Point A,Point B){return ClearLane(A,B,0);};
        DriveTrafficRetry=FMath::Max(0.,DriveTrafficRetry-Seconds);
        if(!Free({Old.X,Old.Y},P)){
            ShilnaGroundVehicleRamp.Reset();
            DriveConvoyWait+=Seconds;
            if(DriveConvoyWait<=1.2&&!ClearLane({Old.X,Old.Y},P,1)){AdvanceVisualFacing(Dt,false,true);return;}
            if(DriveTrafficRetry<=0.){FCShilnaWater::Yield(Moves,{Old.X,Old.Y},DriveBounds,Clear,Free);DriveTrafficRetry=.35;}
            AdvanceVisualFacing(Dt,false,true);return;
        }
        if(DriveTrafficFollow>0.){DriveTrafficFollow-=Seconds;AdvanceVisualFacing(Dt,false,true);return;}
        DriveConvoyWait=0.;Point Probe;const Point At{Old.X,Old.Y};
        if(LookAhead(Seconds,DriveTrafficLook,At,Moves,Probe)&&!ClearLane(At,Probe,-1)){
            if(!ClearLane(At,LeadProbe(At,Probe),1)){DriveTrafficFollow=.18;AdvanceVisualFacing(Dt,false,true);return;}
            if(FCShilnaWater::Lane(Moves,At,DriveBounds,Clear,Free))return;
        }
    }
    FHitResult Hit;
    SetActorLocation(Next,true,&Hit);
    const FVector Actual=GetActorLocation();
    const FVector Step=Actual-Old;
    const double TravelCm=Step.Size2D();
    const bool bMoving=FCBoardTravelArt::HasTravel(TravelCm);
    // Queue advancement is provisional until the engine actually reaches the
    // requested XY, including a sweep shortened by collision. A shortfall of less
    // than a centimetre used to discard a waypoint despite never arriving there.
    const bool bReached=FCBoardWaypointReceipt::Arrived(FVector::DistSquared2D(Actual,Next));
    if(bShilnaTerrainPresentation&&(bMoving||(bReached&&!Candidate.Count)))
        RefreshShilnaPresentation(bReached&&!Candidate.Count);
    // Keep the existing gameplay-facing threshold. Account for all measured
    // travel in the visual wheels/feet, including an incomplete sweep.
    if(!bPaceVehicle&&Step.SizeSquared2D()>1.e-2)DesiredVisualYaw=FMath::Atan2(Step.Y,Step.X);
    if(bMoving)CosmeticTravelMeters+=TravelCm*.01;
    if(!bReached)
    {
        AdvanceVisualFacing(Dt,bMoving,bPaceVehicle);
        Block();return; // Preserve original queue; existing bounded recovery owns retries.
    }
    DriveRecovery.Progress(TravelCm);
    Moves=Candidate;
    if(!Moves.Count){ShilnaGroundVehicleRamp.Reset();DriveRecovery.Reset();}
    bBlocked=false;
    AdvanceVisualFacing(Dt,bMoving,bPaceVehicle);
    if(!Moves.Count&&!HasAmbientArtMotion()&&!HasVisualSettle())SetActorTickEnabled(false);
}
