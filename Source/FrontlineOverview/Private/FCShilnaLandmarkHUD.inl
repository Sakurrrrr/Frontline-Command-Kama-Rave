// Static source-authenticated landmarks for Shilna Plus only. Presentation only.
// Never creates an actor or changes match goals, orders, collisions, or visibility.
#include "FCBoardPlaceCaptions.h"
namespace FCShilnaLandmarkHUD
{
    namespace
    {
        struct FPlace
        {
            FVector Position;
            FString Label;
        };
        // Verified native tanks, grounded decorative football field and original bridge deck.
        // Coordinates in final UE cm. Bridge 98102 has 10 source dwellings within 250 cm.
        const FPlace Places[]=
        {
            {{-2449.55349,541.418648,41.774},TEXT("\u041d\u0435\u0444\u0442\u0435\u0431\u0430\u0437\u0430")}, // Depot_tall_00 source 98871 / mesh 199.
            {{3073.75,-5650.,.6874},TEXT("\u0428\u043a\u043e\u043b\u044c\u043d\u043e\u0435 \u043f\u043e\u043b\u0435")}, // FootballPitch.json center + apron height + 2 cm visual lift.
            {{5664.502716,3608.356476,-31.0944},TEXT("\u0421\u0442\u0430\u0440\u044b\u0439 \u043c\u043e\u0441\u0442")}, // Bridge_Game_98102 source 97535 / mesh 37.
        };

        constexpr double HiddenDistanceCm=3700.;
        constexpr double FullDistanceCm=6700.;

        double OpacityAt(double Distance)
        {
            if(!FMath::IsFinite(Distance))return 0.;
            const double T=FMath::Clamp((Distance-HiddenDistanceCm)/(FullDistanceCm-HiddenDistanceCm),0.,1.);
            return T*T*(3.-2.*T);
        }

        void DrawBoard(AHUD& HUD,APlayerController& PC,const FCShilnaHUDProjection& Projection,
            double W,double H,double ScoreWidth,bool bScenery,bool bHelp,double CameraDistance,
            const AFCOverviewGameMode* SoloMarkerSource)
        {
            if(W<620.||H<400.||PC.IsInputKeyDown(EKeys::H))return;
            const float Alpha=bScenery?1.f:static_cast<float>(OpacityAt(CameraDistance));
            if(Alpha<.12f)return;

            using FCOverviewMap::Rect;
            std::array<Rect,32> Used{};
            std::size_t Index=0;
            const auto Reserve=[&](Rect R){if(Index<Used.size())Used[Index++]=R;};
            Reserve({8.,8.,ScoreWidth+12.,bScenery?72.:155.});
            if(!bScenery)
            {
                Reserve({FMath::Max(0.,W-390.),8.,382.,100.}); // Unit selection/commands.
                Reserve({8.,H-39.,W-16.,31.}); // Context prompts.
                if(bHelp)Reserve({8.,H-174.,ScoreWidth+12.,164.});
                const Rect Mini=FCOverviewMap::Layout(static_cast<int>(W),static_cast<int>(H),FCOverviewMap::Compact);
                if(Mini.w>0.)Reserve({Mini.x-6.,Mini.y-32.,Mini.w+12.,Mini.h+38.});
                // Networked matches have no solo GameMode. Reserve the actual LAN
                // map-label rectangles; this data is only used for text overlap.
                if(!SoloMarkerSource)for(const auto& Area:FCShilnaObjectiveAreas::Areas)
                {
                    FVector2D Mid;
                    if(Projection.Project({Area.Center.X,Area.Center.Y,0.},Mid))
                        Reserve({Mid.X-92.,Mid.Y-15.,184.,26.});
                }
                if(SoloMarkerSource)for(int32 I=0;I<3;++I)
                {
                    FVector Center;float Radius;
                    FVector2D Mid;
                    if(!SoloMarkerSource->GetSoloMapMarkerGeometry(I,Center,Radius)||
                       !Projection.Project(Center+FVector(0,0,36.),Mid))continue;
                    double X=Mid.X-95.,Y=Mid.Y-19.,R=Mid.X+95.,B=Mid.Y+22.;
                    for(const FVector& V:{FVector(Radius,0,4.),FVector(-Radius,0,4.),
                                          FVector(0,Radius,4.),FVector(0,-Radius,4.)})
                    {
                        FVector2D E;
                        if(Projection.Project(Center+V,E))
                        { X=FMath::Min(X,E.X-4.);Y=FMath::Min(Y,E.Y-4.);R=FMath::Max(R,E.X+4.);B=FMath::Max(B,E.Y+4.); }
                    }
                    Reserve({X,Y,R-X,B-Y});
                }
            }

            const float TextScale=W>=1200.?.86f:.76f;
            for(const auto& P:Places)
            {
                FVector2D Pin;
                if(!Projection.Project(P.Position,Pin)||
                   !FCOverviewMap::Contains({4.,4.,W-8.,H-8.},Pin.X,Pin.Y))continue;
                const Rect PinRect{Pin.X-4.,Pin.Y-4.,8.,8.};
                bool bObscured=false;
                for(std::size_t I=0;I<Index&&!bObscured;++I)
                    bObscured=FCSoloLabelLayout::Intersects(PinRect,Used[I]);
                if(bObscured)continue;
                float TW=0.f,TH=0.f;
                HUD.GetTextSize(P.Label,TW,TH,nullptr,TextScale);
                const auto Box=FCSoloLabelLayout::Place(static_cast<int>(W),static_cast<int>(H),
                    Pin.X,Pin.Y,TW+14.,TH+8.,std::span<const Rect>(Used.data(),Index));
                if(!Box)continue;
                const auto& R=*Box;
                HUD.DrawLine(Pin.X,Pin.Y,FMath::Clamp(Pin.X,R.x,R.x+R.w),R.y+R.h*.5,
                    FLinearColor(.61f,.80f,.76f,.72f*Alpha),1.f);
                HUD.DrawRect(FLinearColor(.04f,.09f,.11f,.86f*Alpha),R.x,R.y,R.w,R.h);
                HUD.DrawRect(FLinearColor(.47f,.69f,.65f,.78f*Alpha),R.x,R.y,2.f,R.h);
                HUD.DrawRect(FLinearColor(.74f,.91f,.86f,.86f*Alpha),Pin.X-1.6f,Pin.Y-1.6f,3.2f,3.2f);
                HUD.DrawText(P.Label,FLinearColor(.88f,.95f,.93f,Alpha),R.x+7.,R.y+4.,nullptr,TextScale);
                Reserve(R);
            }
        }
        void Draw(AHUD& HUD,APlayerController& PC,const AFCOverviewPawn& Pawn,
            const AFCOverviewGameMode* Mode,const FCShilnaHUDProjection& Projection,double W,double H,double ScoreWidth,bool bScenery)
        {
            if(!Mode||!Mode->UsesShilnaSourceCover())return;
            FVector Eye;FRotator ViewRotation;PC.GetPlayerViewPoint(Eye,ViewRotation);
            DrawBoard(HUD,PC,Projection,W,H,ScoreWidth,bScenery,Pawn.IsHelpVisible(),FVector::Dist(Eye,Pawn.GetActorLocation()),Mode);
        }
    }
}

void FCBoardPlaceCaptions::DrawShilna(AHUD& HUD,APlayerController& PC,const FCShilnaHUDProjection& Projection,
    double CameraDistance,double W,double H,double ScoreWidth,bool bHelp)
{
    FCShilnaLandmarkHUD::DrawBoard(HUD,PC,Projection,W,H,ScoreWidth,false,bHelp,CameraDistance,nullptr);
}

#if WITH_DEV_AUTOMATION_TESTS
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFCShilnaLandmarkHUDTest,"Frontline.Shilna.LandmarkHUD",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FFCShilnaLandmarkHUDTest::RunTest(const FString&)
{
    using namespace FCShilnaLandmarkHUD;
    TestEqual(TEXT("Only the three agreed names have pins"),static_cast<int32>(UE_ARRAY_COUNT(Places)),3);
    TestEqual(TEXT("No landmark label while inspecting models"),OpacityAt(3000.),0.);
    TestTrue(TEXT("Labels fade continuously between close and medium"),OpacityAt(5000.)>.25&&OpacityAt(5000.)<.6);
    TestEqual(TEXT("Full view readability"),OpacityAt(16000.),1.);
    const FCOverviewMap::Rect Mask[]={{100.,90.,350.,170.},{750.,490.,200.,200.}};
    const auto Box=FCSoloLabelLayout::Place(980,710,460.,258.,140.,23.,Mask);
    TestTrue(TEXT("Readable offset outside reserved score/zone boxes"),Box.has_value());
    if(Box)for(const auto& Block:Mask)
        TestFalse(TEXT("Caption avoids reserved area"),FCSoloLabelLayout::Intersects(*Box,Block));
    return true;
}
#endif
