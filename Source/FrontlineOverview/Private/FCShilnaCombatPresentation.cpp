#include "FCShilnaCombatPresentation.h"
#include "Engine/World.h"
#include "GameFramework/HUD.h"
#include "GameFramework/PlayerController.h"
#include "FCSoloLabelLayout.h"
#include "FCShilnaFigureScale.h"

namespace
{
    namespace CuePolicy=FCShilnaCombatCuePolicy;
    using Style=FCShilnaCombatPresentation::EStyle;
    constexpr double Lifetime=.33; // Short illustrative animation, not simulation.
    constexpr double InitialDisplayAge=.012; // On the first rendered frame, draw a visible source accent.
    double CuePaintAge(double Now,double& FirstPresented)
    {
        if(FirstPresented<0.)FirstPresented=Now;
        return InitialDisplayAge+FMath::Max(0.,Now-FirstPresented);
    }
    double CueStrokeTail(double Age,double Flash,double T)
    {
        return Age<Flash?0.:FMath::Max(0.,T-.31);
    }
    struct Look { FLinearColor Ink;double Flash,Transit,Width,Spark; };
    Look Palette(Style S)
    {
        switch(S)
        {
        case Style::Repair: return {FLinearColor(.29f,.92f,.65f,.96f),.095,.13,1.3,4.0};
        case Style::Heavy: return {FLinearColor(1.f,.57f,.23f,.98f),.09,.15,2.1,7.0};
        case Style::Arc: return {FLinearColor(1.f,.74f,.38f,.97f),.065,.19,1.65,5.1};
        default: return {FLinearColor(.99f,.81f,.46f,.98f),.065,.09,1.35,4.5};
        }
    }
    bool ToScreen(const APlayerController* PC,const FVector& World,FVector2D& Out)
    {
        return PC->ProjectWorldLocationToScreen(World,Out,false)&&FMath::IsFinite(Out.X)&&FMath::IsFinite(Out.Y);
    }
    void Line(AHUD* HUD,int32 W,int32 H,FVector2D A,FVector2D B,FLinearColor Ink,double Width)
    {
        FCOverviewMap::Point P{A.X,A.Y},Q{B.X,B.Y};
        if(FCSoloLabelLayout::ClipOrderLine(W,H,P,Q))
            HUD->DrawLine(P.x,P.y,Q.x,Q.y,Ink,Width);
    }
    void Accent(AHUD* HUD,int32 W,int32 H,FVector2D P,double R,const FLinearColor& Ink,bool bRepair)
    {
        if(!FCOverviewMap::Contains({0.,0.,double(W),double(H)},P.X,P.Y))return;
        if(bRepair)
        {
            Line(HUD,W,H,P-FVector2D(R,0.),P+FVector2D(R,0.),Ink,1.65);
            Line(HUD,W,H,P-FVector2D(0.,R),P+FVector2D(0.,R),Ink,1.65);
            return;
        }
        // Hand-drawn spark, no dynamic lights, particles, explosions or physics bodies.
        const FLinearColor Core(1.f,.91f,.65f,Ink.A);
        Line(HUD,W,H,P-FVector2D(R,0.),P+FVector2D(R,0.),Core,1.55);
        Line(HUD,W,H,P-FVector2D(0.,R),P+FVector2D(0.,R),Core,1.55);
        Line(HUD,W,H,P-FVector2D(.54*R,.54*R),P+FVector2D(.54*R,.54*R),Ink,1.15);
        Line(HUD,W,H,P-FVector2D(.54*R,-.54*R),P+FVector2D(.54*R,-.54*R),Ink,1.15);
    }
}

namespace FCShilnaCombatPresentation
{
    void Emit(UWorld* World,const FVector& From,const FVector& To,bool bOriginVisible,
              bool bImpactVisible,bool bScoredHit,EStyle S)
    {
        if(!World||!IsInGameThread()||World->GetNetMode()==NM_DedicatedServer)return;
        uint8 Bits=0;
        if(bOriginVisible&&!From.ContainsNaN())Bits|=CuePolicy::Origin;
        if(bImpactVisible&&!To.ContainsNaN())Bits|=CuePolicy::Impact;
        if(Bits)if(auto* FX=World->GetSubsystem<UFCShilnaCombatPresentationSubsystem>())
            FX->Queue(From,To,Bits,bScoredHit,S);
    }
    void DrawHUD(AHUD* HUD,APlayerController* PC,int32 W,int32 H)
    {
        if(!HUD||!PC||!PC->IsLocalController()||W<9||H<9)return;
        if(UWorld* World=PC->GetWorld())if(auto* FX=World->GetSubsystem<UFCShilnaCombatPresentationSubsystem>())
            FX->Draw(HUD,PC,W,H);
    }
}

void EmitShilnaCombatCue(UWorld* World,const FVector& From,const FVector& To,EFCFullPortSide /*AttackerSide*/,
                          uint8 VisibilityMaskSnapshot,uint8 CosmeticKind)
{
    using namespace FCShilnaCombatPresentation;
    const auto P=CuePolicy::VisibleParts(VisibilityMaskSnapshot);
    const auto S=CosmeticKind<=static_cast<uint8>(EStyle::Arc)?static_cast<EStyle>(CosmeticKind):EStyle::Light;
    Emit(World,From,To,P.Start,P.End,true,S);
}
bool UFCShilnaCombatPresentationSubsystem::DoesSupportWorldType(EWorldType::Type Type) const
{
    return Type==EWorldType::Game||Type==EWorldType::PIE||Type==EWorldType::GamePreview;
}
void UFCShilnaCombatPresentationSubsystem::Queue(const FVector& From,const FVector& To,uint8 Visibility,
                                                bool bScoredHit,Style S)
{
    const auto P=CuePolicy::VisibleParts(Visibility);
    if(!GetWorld()||(!P.Start&&!P.End))return;
    // Do not store even the coordinate of an unseen endpoint in the presentation buffer.
    FCue Event;
    Event.Born=GetWorld()->GetRealTimeSeconds();
    Event.Style=S; Event.bHit=bScoredHit; Event.Visibility=CuePolicy::Normalize(Visibility);
    if(P.Start)Event.Origin=From;
    if(P.End)Event.Impact=To;
    Cues[WriteIndex]=Event;WriteIndex=CuePolicy::NextSlot(WriteIndex);
    MostRecentEnd=Event.Born+Lifetime;
}
void UFCShilnaCombatPresentationSubsystem::Draw(AHUD* HUD,APlayerController* PC,int32 W,int32 H)
{
    const double Now=GetWorld()->GetRealTimeSeconds();
    if(Now>MostRecentEnd)return;
    for(FCue& C:Cues)
    {
        if(!C.Visibility)continue;
        const double EventAge=Now-C.Born;
        if(EventAge<0.||EventAge>Lifetime){C.Visibility=0;continue;}
        const auto P=CuePolicy::VisibleParts(C.Visibility);
        const auto L=Palette(C.Style);
        const bool bRepair=C.Style==Style::Repair;
        FVector2D A=FVector2D::ZeroVector,B=FVector2D::ZeroVector;
        const bool a=P.Start&&ToScreen(PC,C.Origin,A),b=P.End&&ToScreen(PC,C.Impact,B);
        if(!a&&!b)continue;
        // A HUD snapshot can be drawn well after the board event. A short frame hitch
        // used to skip the entire origin animation before this cue was even painted.
        // Do not change the event's expiration or gameplay clocks: only the paint phase.
        const double Age=CuePaintAge(Now,C.FirstPresentedAt);
        if(a&&Age<L.Flash)
            Accent(HUD,W,H,A,L.Spark*(.7+Age/L.Flash),L.Ink.CopyWithNewOpacity(1.-Age/L.Flash),bRepair);
        if(a&&b&&P.Path&&Age<L.Transit)
        {
            const double T=FMath::Clamp(Age/L.Transit,0.,1.);
            // Keep the decorative opening stroke attached to the visible source
            // until the accent itself fades. The travel-only tail can separate afterwards.
            const double Prev=CueStrokeTail(Age,L.Flash,T);
            const auto WorldPath=[&](double Alpha){
                FVector Q=FMath::Lerp(C.Origin,C.Impact,Alpha);
                if(C.Style==Style::Arc)Q.Z+=25.*FCShilnaFigureScale::Body*4.*Alpha*(1.-Alpha); // miniature HUD art only.
                return Q;
            };
            FVector2D Tip,Tail;
            if(ToScreen(PC,WorldPath(T),Tip)&&ToScreen(PC,WorldPath(Prev),Tail)){
                Line(HUD,W,H,Tail,Tip,L.Ink.CopyWithNewOpacity(.28f),L.Width+2.35);
                Line(HUD,W,H,Tail,Tip,L.Ink,L.Width);
            }
        }
        // If only the receiver was known at event time, never create a path or a direction;
        // the little impact animation starts immediately at that known location.
        const double EndAt=P.Path?L.Transit:0.;
        if(b&&C.bHit&&Age>=EndAt)
        {
            const double F=FMath::Clamp((Age-EndAt)/(Lifetime-EndAt),0.,1.);
            Accent(HUD,W,H,B,L.Spark*(.55+1.4*F),L.Ink.CopyWithNewOpacity(.90*(1.-F)),bRepair);
        }
    }
}

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFCShilnaCuePaint,"Frontline.Shilna.Presentation.CueOpening",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FFCShilnaCuePaint::RunTest(const FString&)
{
    double First=-1.;
    const double Born=2.;
    // An artificial HUD frame delay; not a simulation or combat test.
    const double FirstFrame=Born+.11;
    const auto Age=CuePaintAge(FirstFrame,First);
    const auto Visual=Palette(Style::Light);
    TestTrue(TEXT("Delayed first paint still displays the accent at its source"),Age>0.&&Age<Visual.Flash);
    TestTrue(TEXT("Visual timing advances normally after first display"),FMath::IsNearlyEqual(CuePaintAge(FirstFrame+.025,First),Age+.025,1.e-6));
    TestTrue(TEXT("Opening stroke is attached to its exact visible origin"),
        CueStrokeTail(Age,Visual.Flash,FMath::Clamp(Age/Visual.Transit,0.,1.))==0.);
    TestTrue(TEXT("Only the later tail may separate from origin"),CueStrokeTail(.083,Visual.Flash,.92)>0.);
    TestTrue(TEXT("Both visible endpoints can be linked"),CuePolicy::VisibleParts(CuePolicy::Origin|CuePolicy::Impact).Path);
    TestFalse(TEXT("Unknown source must never create a path"),CuePolicy::VisibleParts(CuePolicy::Impact).Path);
    TestTrue(TEXT("Cue remains short independently of paint start"),Lifetime<.5);
    return !HasAnyErrors();
}
#endif
