#include "FCFullPortUnits.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFCSoloCosmeticPartsRuntime, "Frontline.Solo.CosmeticParts",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFCSoloCosmeticPartsRuntime::RunTest(const FString&)
{
    auto* World=UWorld::CreateWorld(EWorldType::Game,false,FName(TEXT("FCSoloCosmeticPartsAudit")));
    if(!TestNotNull(TEXT("Transient render fixture world"),World))return false;
    auto* Foot=World->SpawnActor<AFCFullPortUnit>();
    auto* Rotor=World->SpawnActor<AFCFullPortUnit>();
    auto* Wing=World->SpawnActor<AFCFullPortUnit>();
    if(!Foot||!Rotor||!Wing)
    {
        AddError(TEXT("Unable to allocate visual probes"));
        World->DestroyWorld(false);
        return false;
    }
    Foot->Configure(1,EFCFullPortSide::Player,EFCFullPortRole::Scout,nullptr);
    Rotor->Configure(2,EFCFullPortSide::Player,EFCFullPortRole::Carrier,nullptr);
    Wing->Configure(3,EFCFullPortSide::Player,EFCFullPortRole::Carrier,nullptr);
    TestTrue(TEXT("Packed foot visual bound"),Foot->ApplyRustUnitAppearance(0,3)&&Foot->HasNativeFootParts());
    TestTrue(TEXT("Packed rotating visual bound"),Rotor->ApplyRustUnitAppearance(0,18)&&Rotor->HasNativeRotorParts());
    TestTrue(TEXT("Packed wing figure has ordinary render motion"),Wing->ApplyRustUnitAppearance(0,21)&&Wing->IsActorTickEnabled());
    TArray<UStaticMeshComponent*> WingParts;Wing->GetComponents<UStaticMeshComponent>(WingParts);
    const auto* WingBody=WingParts.FindByPredicate([](const UStaticMeshComponent* C){return IsValid(C)&&C->GetFName()==TEXT("UnitModel");});
    if(TestNotNull(TEXT("Wing mesh component"),WingBody))
    {
        const auto* Art=(*WingBody)->GetAttachParent();
        if(TestNotNull(TEXT("Visual pivot only"),Art)){
            const auto Ground=Wing->GetActorTransform();
            Wing->Tick(.1f);const auto Before=Art->GetRelativeLocation();
            Wing->Tick(.1f);
            TestFalse(TEXT("Cosmetic hover changes the art height"),Art->GetRelativeLocation().Equals(Before,.001));
            TestTrue(TEXT("Cosmetic hover does not alter game position, rotation or collision root"),Wing->GetActorTransform().Equals(Ground,.001));
            const auto Rest=Art->GetRelativeLocation();
            Wing->SetSimulationPaused(true);Wing->Tick(.1f);
            TestTrue(TEXT("Idle artwork respects pause"),Art->GetRelativeLocation().Equals(Rest,.001));
        }
    }
    const auto Find=[](const AActor* Actor,FName Name)->const UStaticMeshComponent*
    {
        TArray<UStaticMeshComponent*> Pieces;
        Actor->GetComponents<UStaticMeshComponent>(Pieces);
        for(const auto* Piece:Pieces)if(IsValid(Piece)&&Piece->GetFName()==Name)return Piece;
        return nullptr;
    };
    const auto* Torso=Find(Foot,FName(TEXT("UnitModel")));
    if(TestNotNull(TEXT("Separate torso component"),Torso))
    {
        TestTrue(TEXT("Verified foot parts schedule idle updates"),Foot->IsActorTickEnabled());
        const auto Root=Foot->GetActorTransform();
        const auto Loc=Torso->GetRelativeLocation();
        Foot->Tick(.1f);
        const auto Idle=Torso->GetRelativeLocation();
        TestFalse(TEXT("Torso moves while figure is idle"),Idle.Equals(Loc,.001));
        Foot->SetSimulationPaused(true);
        Foot->Tick(.1f);
        TestTrue(TEXT("Idle pose freezes during pause"),Torso->GetRelativeLocation().Equals(Idle,.001));
        Foot->SetSimulationPaused(false);
        Foot->Tick(.1f);
        TestFalse(TEXT("Idle pose resumes after pause"),Torso->GetRelativeLocation().Equals(Idle,.001));
        TestTrue(TEXT("Idle never changes the unit transform"),Foot->GetActorTransform().Equals(Root,.001));
    }
    const auto* Leg=Find(Foot,FName(TEXT("RustFootLeftArt")));
    const auto* Spin=Find(Rotor,FName(TEXT("RustRotorVisual")));
    if(TestNotNull(TEXT("Individual leg component"),Leg)&&TestNotNull(TEXT("Individual rotating component"),Spin))
    {
        const auto BeforeLeg=Leg->GetRelativeRotation();
        const auto BeforeSpin=Spin->GetRelativeRotation();
        const auto BeforeRotorLocation=Rotor->GetActorLocation();
        const auto BeforeRotorRotation=Rotor->GetActorRotation();
        const FCFullPortOrder::Bounds Board{{-2000.,-2000.},{2000.,2000.}};
        TestTrue(TEXT("Fictional board move for the test"),Foot->IssueMove(FVector2D(300,0),FCFullPortOrder::Pace::Move,false,Board));
        Foot->Tick(.05f);
        Rotor->Tick(.05f);
        TestFalse(TEXT("Leg rotates as separate visible geometry"),Leg->GetRelativeRotation().Equals(BeforeLeg,.001));
        TestFalse(TEXT("A visual rotor spins even at idle"),Spin->GetRelativeRotation().Equals(BeforeSpin,.001));
        TestTrue(TEXT("Visual spin never moves the gameplay root"),Rotor->GetActorLocation().Equals(BeforeRotorLocation,.01));
        TestTrue(TEXT("Visual spin never rotates the gameplay root"),Rotor->GetActorRotation().Equals(BeforeRotorRotation,.01));
    }
    int32 WheelVariants=0;
    for(int32 G=0;G<7;++G)for(int32 Local:{49,60,63})
    {
        auto* Utility=World->SpawnActor<AFCFullPortUnit>(AFCFullPortUnit::StaticClass(),FVector(0,3200,0),FRotator::ZeroRotator);
        if(!TestNotNull(TEXT("Inert decorative utility figure"),Utility))continue;
        Utility->Configure(30+WheelVariants,EFCFullPortSide::Player,EFCFullPortRole::Carrier,nullptr);
        const bool Bound=Utility->ApplyRustUnitAppearance(G,Local);
        const int32 Count=Utility->GetNativeDecorativeWheelCount();
        if(TestTrue(TEXT("Original utility model bound with separate wheel art"),Bound&&(Count==4||Count==6)))++WheelVariants;
        if(G==0&&Local==49&&Count>0){
            TArray<UStaticMeshComponent*> Pieces;Utility->GetComponents<UStaticMeshComponent>(Pieces);
            const auto* Wheel=Pieces.FindByPredicate([](const UStaticMeshComponent* C){return IsValid(C)&&C->ComponentHasTag(TEXT("Frontline.DecorativeWheel"));});
            if(TestNotNull(TEXT("Native decorative wheel component"),Wheel)){
                const auto Before=(*Wheel)->GetRelativeRotation();
                const auto Pivot=(*Wheel)->GetRelativeLocation();
                const FCFullPortOrder::Bounds Board{{-7000.,-7000.},{7000.,7000.}};
                TestTrue(TEXT("A test-board move starts the cosmetic preview"),Utility->IssueMove(FVector2D(400,3200),FCFullPortOrder::Pace::Move,false,Board));
                Utility->Tick(.1f);
                TestFalse(TEXT("Wheel rotates as artwork after a board move"),Before.Equals((*Wheel)->GetRelativeRotation(),.001));
                TestTrue(TEXT("Wheel mounting point stays unchanged"),Pivot.Equals((*Wheel)->GetRelativeLocation(),.001));
                TestTrue(TEXT("Visual wheel has no game collision"),(*Wheel)->GetCollisionEnabled()==ECollisionEnabled::NoCollision);
                const auto* Body=Find(Utility,FName(TEXT("UnitModel")));
                if(TestNotNull(TEXT("Native utility body"),Body)){
                    const UStaticMesh* NearArt=Body->GetStaticMesh().Get();
                    Utility->Halt();const auto Still=Utility->GetActorTransform();
                    Utility->ApplyDecorativeDetailFromView(100000.,false);
                    TestTrue(TEXT("A stationary utility swaps to the original combined mesh at distance"),
                        Body->GetStaticMesh().Get()!=NearArt&&!(*Wheel)->IsVisible()&&Body->GetCollisionEnabled()==ECollisionEnabled::NoCollision);
                    Utility->ApplyDecorativeDetailFromView(1.,false);
                    TestTrue(TEXT("A stationary utility restores the proper separate parts close up"),
                        Body->GetStaticMesh().Get()==NearArt&&(*Wheel)->IsVisible()&&Body->GetCollisionEnabled()==ECollisionEnabled::NoCollision);
                    TestTrue(TEXT("Detail switching leaves the board transform intact"),Still.Equals(Utility->GetActorTransform(),.001));
                }
            }
        }
        Utility->Destroy();
    }
    TestEqual(TEXT("All 21 inert utility appearances retain their separate native art"),WheelVariants,21);
    TestTrue(TEXT("Close combined-size test keeps decorative detail"),FCRustCosmeticMotion::KeepDetailedWheelArt(100.,1000.,false,false));
    TestFalse(TEXT("Far artwork uses the original combined mesh"),FCRustCosmeticMotion::KeepDetailedWheelArt(100.,8000.,true,false));
    TestTrue(TEXT("Hysteresis retains an already visible detail band"),FCRustCosmeticMotion::KeepDetailedWheelArt(100.,4000.,true,false));
    TestFalse(TEXT("Hysteresis prevents oscillation switching back"),FCRustCosmeticMotion::KeepDetailedWheelArt(100.,4000.,false,false));
    TestFalse(TEXT("F8 uses the simpler display earlier"),FCRustCosmeticMotion::KeepDetailedWheelArt(100.,4000.,true,true));
    const bool bOk=!HasAnyErrors();
    World->DestroyWorld(false);
    return bOk;
}
#endif
