#if WITH_DEV_AUTOMATION_TESTS
#include "FCAtnyaLabels.h"
#include "Misc/AutomationTest.h"
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFCAtnyaLabelsTest,"Frontline.Atnya.PassiveVillageLabels",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FFCAtnyaLabelsTest::RunTest(const FString&){
    using namespace FCAtnyaLabels;
    TestEqual(TEXT("Orange captions only"),static_cast<int32>(UE_ARRAY_COUNT(Places)),15);
    TSet<FString> Seen;
    for(const auto& P:Places){
        const auto XY=BoardPoint(P);FString Name(P.Label);
        TestTrue(TEXT("label inside playable artwork"),FMath::Abs(XY.X)<=HalfX&&FMath::Abs(XY.Y)<=HalfY);
        TestTrue(TEXT("has unique display text"),!Name.IsEmpty()&&!Seen.Contains(Name));Seen.Add(Name);
    }
    TestTrue(TEXT("does not obstruct close view"),OpacityAt(1200.)==0.);
    TestTrue(TEXT("labels fade at medium zoom"),OpacityAt(4000.)>.25&&OpacityAt(4000.)<.75);
    TestTrue(TEXT("fully legible overview"),OpacityAt(8000.)==1.);
    return !HasAnyErrors();
}
#endif
