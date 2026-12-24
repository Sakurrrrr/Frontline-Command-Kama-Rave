#include "FCFullPortUnits.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Misc/AutomationTest.h"
#include "Misc/Guid.h"
#include "UObject/Package.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "FCShilnaBoardPace.h"
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFCShilnaInfantryGait,"Frontline.Shilna.Presentation.InfantryGait",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FFCShilnaInfantryGait::RunTest(const FString&)
{
    const FString Pack=FString::Printf(TEXT("/Temp/FCGaitQA_%s/ShilnaMatchPlus"),*FGuid::NewGuid().ToString(EGuidFormats::Digits));
    UPackage* Pkg=CreatePackage(*Pack);
    UWorld* W=UWorld::CreateWorld(EWorldType::Game,false,FName(TEXT("ShilnaMatchPlus")),Pkg);
    if(!TestNotNull(TEXT("Transient test world"),W))return false;
    bool Ok=true;auto* U=W->SpawnActor<AFCFullPortUnit>();
    if(!TestNotNull(TEXT("Real gameplay unit"),U)){W->DestroyWorld(false);return false;}
    U->SetActorLocation(FVector(0,0,66));U->Configure(31,EFCFullPortSide::Player,EFCFullPortRole::Guard,nullptr);
    U->ConfigureShilnaPresentation(20.);U->BindBoardCard(3);
    Ok&=TestTrue(TEXT("Real split-art resolves on the actual miniature branch"),U->ApplyRustUnitAppearance(0,3)&&
        U->HasNativeFootParts()&&U->GetRustVisualPath().Contains(TEXT("ShilnaFieldRevision")));
    UStaticMeshComponent* L=nullptr;UStaticMeshComponent* R=nullptr;
    TInlineComponentArray<UStaticMeshComponent*> Parts(U);
    for(auto* C:Parts){if(C->GetName()==TEXT("RustFootLeftArt"))L=C;else if(C->GetName()==TEXT("RustFootRightArt"))R=C;}
    if(!L||!R||!L->GetStaticMesh()||!R->GetStaticMesh()){AddError(TEXT("Missing authored split limbs"));W->DestroyWorld(false);return false;}
    auto Bottom=[](const UStaticMeshComponent* C){
        const FBox B=C->GetStaticMesh()->GetBoundingBox();const auto X=C->GetRelativeTransform();double Low=1.e10;
        for(int i=0;i<8;i++){const FVector Corner((i&1)?B.Max.X:B.Min.X,(i&2)?B.Max.Y:B.Min.Y,(i&4)?B.Max.Z:B.Min.Z);
          Low=FMath::Min(Low,X.TransformPosition(Corner).Z);}
        return Low;
    };
    const double L0=Bottom(L),R0=Bottom(R);const FVector Origin=U->GetActorLocation();
    const float Dt=1.f/60.f;const auto Box=FCFullPortOrder::Bounds{};
    Ok&=TestTrue(TEXT("Normal move order accepted"),U->IssueMove(FVector2D(Origin.X+1500.,Origin.Y),FCFullPortOrder::Pace::Move,false,Box));
    auto Ref=U->GetMoveQueue();FCFullPortOrder::Point P{Origin.X,Origin.Y};
    double MaxGait=0.,WorstGround=0.,WorstPen=0.,WorstOrder=0.;int Strides=0;double Prev=L->GetRelativeRotation().Pitch;
    for(int I=0;I<240;++I){ // same 860 cm of walking at half speed
        P=FCFullPortOrder::Advance(Ref,P,Dt,FCShilnaBoardPace::LegacyCruise);U->Tick(Dt);
        const double A=L->GetRelativeRotation().Pitch,Left=Bottom(L)-L0,Right=Bottom(R)-R0;
        WorstGround=FMath::Max(WorstGround,FMath::Abs(FMath::Min(Left,Right)));
        WorstPen=FMath::Max(WorstPen,-FMath::Min(Left,Right));MaxGait=FMath::Max(MaxGait,FMath::Abs(A));
        if(Prev<=0.&&A>0.)++Strides;Prev=A;
        WorstOrder=FMath::Max(WorstOrder,FVector2D::Distance(FVector2D(U->GetActorLocation()),FVector2D(P.X,P.Y)));
    }
    Ok&=TestTrue(TEXT("Actual leg rotates and alternates"),MaxGait>10.&&Strides>=2);
    Ok&=TestTrue(TEXT("A stance support remains on the original contact plane"),WorstGround<.03&&WorstPen<.03);
    Ok&=TestTrue(TEXT("Gameplay root follows unchanged move solver"),WorstOrder<.03);
    const auto BeforePause=L->GetRelativeTransform();const FVector Root=U->GetActorLocation();
    U->SetSimulationPaused(true);U->Tick(Dt);
    Ok&=TestTrue(TEXT("Pause freezes feet and simulation"),L->GetRelativeTransform().Equals(BeforePause,1.e-6)&&Root.Equals(U->GetActorLocation(),1.e-6));
    U->SetSimulationPaused(false);U->Halt();for(int I=0;I<120;++I)U->Tick(Dt);
    Ok&=TestTrue(TEXT("Stop settles both feet without moving the unit"),FMath::Abs(L->GetRelativeRotation().Pitch)<.01&&
        FMath::Abs(R->GetRelativeRotation().Pitch)<.01&&Root.Equals(U->GetActorLocation(),1.e-6));
    UE_LOG(LogTemp,Display,TEXT("SHILNA_GAIT_ACTOR_%s stride_crossings=%d max_leg_angle_deg=%.3f support_err_local_cm=%.5f order_err_world_cm=%.5f"),
        Ok?TEXT("PASS"):TEXT("FAIL"),Strides,MaxGait,WorstGround,WorstOrder);
    W->DestroyWorld(false);return Ok;
}
#endif
