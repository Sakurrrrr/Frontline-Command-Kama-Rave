#if WITH_DEV_AUTOMATION_TESTS
#include "FCShilnaTonalBalance.h"
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFCShilnaTonalBalanceTest, "Frontline.Shilna.Lighting.HighlightsOnly",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FFCShilnaTonalBalanceTest::RunTest(const FString& Parameters)
{
    using namespace FCShilnaTonalBalance;
    FPostProcessSettings P;
    SetGrade(P);
    TestTrue(TEXT("Highlight gain overridden and neutral across channels"), P.bOverride_ColorGainHighlights
        && P.ColorGainHighlights==FVector4(1.,1.,1.,HighlightGain));
    TestTrue(TEXT("Soft highlight transition starts above middle grey"),
        P.bOverride_ColorCorrectionHighlightsMin && P.ColorCorrectionHighlightsMin>.18f
        && P.bOverride_ColorCorrectionHighlightsMax
        && P.ColorCorrectionHighlightsMax>P.ColorCorrectionHighlightsMin);
    TestTrue(TEXT("Highlights attenuate gently"), HighlightGain>.75f && HighlightGain<1.f);
    TestFalse(TEXT("Leaves global gain, shadows and midtones unchanged"), P.bOverride_ColorGain
        || P.bOverride_ColorGainShadows || P.bOverride_ColorGainMidtones);
    TestFalse(TEXT("Leaves exposure, bloom and tone curve unchanged"), P.bOverride_AutoExposureBias
        || P.bOverride_AutoExposureMethod || P.bOverride_ToneCurveAmount || P.bOverride_BloomIntensity
        || P.bOverride_FilmSlope || P.bOverride_FilmShoulder || P.bOverride_FilmWhiteClip);
    return true;
}
#endif
