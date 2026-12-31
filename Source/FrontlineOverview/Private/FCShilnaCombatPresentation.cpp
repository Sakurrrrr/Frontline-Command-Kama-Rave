#include "FCShilnaCombatPresentation.h"
#include "Engine/World.h"
#include "Engine/Texture2D.h"
#include "Components/StaticMeshComponent.h"
#include "FCFullPortUnits.h"
#include "FCMotionFX.h"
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

#include "FCMotionFX.inl"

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
    MostRecentEnd=Event.Born+Lifetime+.45;
}
void UFCShilnaCombatPresentationSubsystem::Draw(AHUD* HUD,APlayerController* PC,int32 W,int32 H)
{
    DrawWakes(HUD,PC,W,H);
    const double Now=GetWorld()->GetRealTimeSeconds();
    if(Now>MostRecentEnd)return;
    int32 Budget=128;
    const auto Glow=[&](FVector2D At,double R,const FLinearColor& Tint,EBlendMode Mode){
        if(Budget<=0||Tint.A<.012f||R<=.5||At.X<0||At.Y<0||At.X>=W||At.Y>=H||!SoftBrush())return;
        --Budget;
        HUD->DrawTexture(Brush.Get(),At.X-R,At.Y-R,2.*R,2.*R,0,0,1,1,Tint,Mode);
    };
    for(FCue& C:Cues)
    {
        if(!C.Visibility)continue;
        const double EventAge=Now-C.Born;
        if(EventAge<0.||EventAge>Lifetime+.45||(C.FirstPresentedAt<0.&&EventAge>Lifetime)){C.Visibility=0;continue;}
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
        const double Px=FMath::Clamp(H/920.,.8,1.5);
        if(a&&Age<L.Flash){
            const double F=Age/L.Flash;
            Glow(A,Px*L.Spark*(1.75+1.6*F),L.Ink.CopyWithNewOpacity(.88*(1.-F)),BLEND_Additive);
        }
        if(b&&C.bHit){
            const double T=Age-(P.Path?L.Transit:0.);
            if(T>=0.&&T<.52){
                const double F=T/.52;
                const double R=L.Spark*Px;
                if(bRepair){
                    Glow(B,R*(1.+F*2.),L.Ink.CopyWithNewOpacity(.54*(1.-F)),BLEND_Additive);
                    for(int32 J=-1;J<=1;++J){
                        const double Growth=F-.10*FMath::Abs(J);
                        if(Growth>0.&&Growth<.74)
                            Accent(HUD,W,H,B+FVector2D(J*R*1.48,-R*Growth*4.),R*.54,L.Ink.CopyWithNewOpacity(.74-Growth),true);
                    }
                }else{
                    const double Fast=FMath::Min(1.,T/.13);
                    Glow(B,R*(1.8+Fast*2.1),FLinearColor(1.f,.4f,.09f,.82*(1.-Fast)),BLEND_Additive);
                    Glow(B,R*1.4,FLinearColor(1.f,.94f,.68f,.95*(1.-Fast)),BLEND_Additive);
                    const double Opacity=(1.-F)*Fast;
                    const double Drift=FMath::Sin(C.Impact.X*.271+C.Impact.Y*.357);
                    for(int32 J=0;J<(C.Style==Style::Light?1:3);++J){
                        const FVector2D Offset(R*(J-1.+Drift)*F*1.55,-R*F*(1.45+.62*J));
                        Glow(B+Offset,R*(1.+F*2.2),FLinearColor(.16f,.135f,.11f,.52*Opacity),BLEND_Translucent);
                    }
                }
            }
        }
        if(Age>=Lifetime)continue;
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
                Glow(Tip,3.*L.Width,L.Ink.CopyWithNewOpacity(.8),BLEND_Additive);
            }
        }
        // If only the receiver was known at event time, never create a path or a direction;
        // the little impact animation starts immediately at that known location.
        const double EndAt=P.Path?L.Transit:0.;
        if(b&&C.bHit&&Age>=EndAt)
        {
            const double F=FMath::Clamp((Age-EndAt)/(Lifetime-EndAt),0.,1.);
            Accent(HUD,W,H,B,L.Spark*(.55+1.4*F),L.Ink.CopyWithNewOpacity(.90*(1.-F)),bRepair);
            if(!bRepair&&F<.83){
                // Short local fragments. No direction information about a concealed emitter.
                const int32 Count=C.Style==Style::Heavy?7:4;
                for(int32 I=0;I<Count;++I){
                    const double Phase=I*2.4+.7;
                    const FVector2D Ray(FMath::Cos(Phase),FMath::Sin(Phase));
                    const FVector2D Tip=B+Ray*(L.Spark*(.4+F*(I%2?3.7:2.6)))+FVector2D(0.,7.*F*F);
                    Line(HUD,W,H,Tip,Tip-Ray*(L.Spark*.51),L.Ink.CopyWithNewOpacity(.83-F),1.24);
                }
            }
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
