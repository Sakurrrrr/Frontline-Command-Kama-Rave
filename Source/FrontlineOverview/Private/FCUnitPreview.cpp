#include "FCUnitPreview.h"
#include "FCRustVisualResolver.h"
#include "PreviewScene.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Engine/StaticMesh.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Components/StaticMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/App.h"
#include "Misc/PackageName.h"
#include "Widgets/SCompoundWidget.h"
#include "Widgets/SLeafWidget.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Text/STextBlock.h"
#include "Rendering/DrawElements.h"
#include "Styling/CoreStyle.h"
#include "InputCoreTypes.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "HAL/FileManager.h"
#include "ImageUtils.h"
#include "TextureResource.h"
#include "HAL/PlatformProcess.h"
#if WITH_EDITOR
#include "AssetCompilingManager.h"
#endif
#endif

namespace
{
// Render-target alpha varies with project postprocessing. This is a solid studio view, not a cutout.
class SStudioImage final : public SLeafWidget
{
public:
    SLATE_BEGIN_ARGS(SStudioImage) {} SLATE_ARGUMENT(const FSlateBrush*, Brush) SLATE_END_ARGS()
    void Construct(const FArguments& A){Brush=A._Brush;}
    FVector2D ComputeDesiredSize(float) const override{return FVector2D(320,210);}
    int32 OnPaint(const FPaintArgs&,const FGeometry& G,const FSlateRect&,FSlateWindowElementList& Out,
                  int32 Layer,const FWidgetStyle&,bool) const override
    {
        if(Brush&&Brush->GetResourceObject())
        {
            // Letterbox; the fixed render target and the Slate slot must never distort silhouettes.
            const auto S=G.GetLocalSize();
            const float W=FMath::Min(float(S.X),float(S.Y)*1.6f);
            const FVector2f Size(W,W/1.6f);
            const FVector2f Offset((S.X-Size.X)*.5f,(S.Y-Size.Y)*.5f);
            FSlateDrawElement::MakeBox(Out,Layer,G.ToPaintGeometry(Size,FSlateLayoutTransform(Offset)),
                                      Brush,ESlateDrawEffect::NoBlending,FLinearColor::White);
        }
        return Layer;
    }
private: const FSlateBrush* Brush=nullptr;
};

UStaticMesh* MeshAt(const FString& Path)
{
    if(!FPackageName::DoesPackageExist(FPackageName::ObjectPathToPackageName(Path)))return nullptr;
    return LoadObject<UStaticMesh>(nullptr,*Path);
}
UStaticMesh* RosterMesh(int32 Group,int32 Local)
{
    return FCRustVisualResolver::Load(Group,Local,true).Mesh;
}

class SUnitStudio final : public SCompoundWidget
{
public:
    SLATE_BEGIN_ARGS(SUnitStudio) {} SLATE_ATTRIBUTE(int32,Group) SLATE_ATTRIBUTE(int32,LocalCard) SLATE_END_ARGS()
    void Construct(const FArguments& A)
    {
        Group=A._Group; Local=A._LocalCard;
        Brush.DrawAs=ESlateBrushDrawType::Image; Brush.ImageSize=FVector2D(640,400);
        ChildSlot[SNew(SBorder).Padding(0).BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
            .BorderBackgroundColor(FLinearColor(.025f,.036f,.035f,1))
            [SNew(SOverlay)
            +SOverlay::Slot()[SAssignNew(Image,SStudioImage).Tag(FName(TEXT("FCModelPreviewImage"))).Brush(&Brush).Visibility(EVisibility::HitTestInvisible)]
            +SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center).Padding(12)
             [SAssignNew(Empty,STextBlock).Justification(ETextJustify::Center).AutoWrapText(true)
              .Visibility(EVisibility::HitTestInvisible).Text(FText::FromString(TEXT("Выберите карточку подразделения")))]
            +SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Bottom).Padding(9)
             [SAssignNew(Hint,STextBlock).AutoWrapText(true).Visibility(EVisibility::Collapsed)
              .Text(FText::FromString(TEXT("ЛКМ: вращать   •   колесо: масштаб   •   ПКМ: сбросить вид")))]]];
        SetCanTick(true);
    }
    ~SUnitStudio() override
    {
        Brush.SetResourceObject(nullptr);
        // FPreviewScene can uninitialize during engine pre-exit; never dereference cached components here.
        Scene.Reset();
    }
    void Tick(const FGeometry& G,double Now,float Dt) override
    {
        SCompoundWidget::Tick(G,Now,Dt);
        if(G.GetLocalSize().X<1||G.GetLocalSize().Y<1)return;
        const int32 NewGroup=Group.Get(INDEX_NONE),NewLocal=Local.Get(INDEX_NONE);
        if(NewGroup!=LastGroup||NewLocal!=LastLocal)
        {
            LastGroup=NewGroup;LastLocal=NewLocal; Select();
        }
        if(bDirty&&Capture&&Active&&Now>=NextCapture)
        {
            NextCapture=Now+1./30.;
            // A SceneCapture takes a snapshot, not a live feed. In particular a freshly streamed
            // static mesh may have NO render proxy yet (async mesh/material/PSO setup), even though
            // LoadObject and SetStaticMesh have both succeeded. This preview world never ticks.
            Scene->GetWorld()->SendAllEndOfFrameUpdates();
            if(!Body||!Body->GetStaticMesh()||Body->IsCompiling()||Body->IsPSOPrecaching())return;
            if(Body->IsVisible()&&!Body->GetSceneProxy())
            {
                if(Now>=NextProxyRetry){Body->MarkRenderStateDirty();NextProxyRetry=Now+.25;}
                return;
            }
            for(int32 I=0;I<Body->GetNumMaterials();++I)
                if(auto* M=Body->GetMaterial(I);M&&M->IsCompiling())return;
            const FVector At(0,0,FocusHeight);
            const FRotator Rotation(-Pitch,Yaw,0);
            Capture->SetWorldLocationAndRotation(At-Rotation.Vector()*Zoom,Rotation);
            // CaptureScene flushes this preview world before rendering.
            Capture->CaptureScene();
            if(WarmCaptures>0)--WarmCaptures;
            bDirty=WarmCaptures>0;
            if(!bDirty)
            {
                Image->SetVisibility(EVisibility::HitTestInvisible);
                Empty->SetVisibility(EVisibility::Collapsed);
                Hint->SetVisibility(EVisibility::HitTestInvisible);
            }
            Image->Invalidate(EInvalidateWidgetReason::Paint);
        }
    }
#if WITH_DEV_AUTOMATION_TESTS
    bool Ready(int32 G,int32 C) const{return LastGroup==G&&LastLocal==C&&Active&&!bDirty&&WarmCaptures==0;}
    bool SetEvidenceVisible(int32 G,int32 C,bool Show)
    {
        if(LastGroup!=G||LastLocal!=C||!Active||!Body)return false;
        Body->SetVisibility(Show);WarmCaptures=3;bDirty=true;NextCapture=0.;
        return true;
    }
    bool ProbeMissing()
    {
        Tick(FGeometry::MakeRoot(FVector2f(640,400),FSlateLayoutTransform()),FPlatformTime::Seconds(),1.f/60.f);
        return !Active&&!Body&&!bDirty&&Image->GetVisibility()==EVisibility::Collapsed&&
            Empty->GetText().ToString().Contains(TEXT("MODEL_MISSING"));
    }
    // Exercise the same selected mesh, framing and capture path as the live widget. Compare against
    // the same studio without the unit so an always-black target or a floor-only preview cannot pass.
    bool Probe(int32& BodyPixels,int32& RotatedPixels,FString& Reason)
    {
        if(!FApp::CanEverRender()||FParse::Param(FCommandLine::Get(),TEXT("nullrhi")))
        {Reason=TEXT("A real RHI is required for this pixel test");return false;}
        const FGeometry G=FGeometry::MakeRoot(FVector2f(640,400),FSlateLayoutTransform());
        const double T=FPlatformTime::Seconds();
        Tick(G,T,1.f/60.f);
        if(!Active||!Capture||!Body||!Body->GetStaticMesh()){Reason=TEXT("No native mesh or capture");return false;}
        if(Body->GetStaticMesh()->GetPathName()!=FCRustVisualResolver::Describe(LastGroup,LastLocal).ExpectedPath(true))
        {Reason=TEXT("The displayed mesh is not the selected card's exact reference");return false;}
        auto Read=[&](double When,bool bVisible,TArray<FColor>& Out){
            SetEvidenceVisible(LastGroup,LastLocal,bVisible);
            const double End=FPlatformTime::Seconds()+25.;
            for(int32 I=0;I<1000&&FPlatformTime::Seconds()<End;++I)
            {
#if WITH_EDITOR
                FAssetCompilingManager::Get().ProcessAsyncTasks(false);
#endif
                Tick(G,When+I*.04,1.f/60.f);
                auto* Resource=Capture->TextureTarget->GameThread_GetRenderTargetResource();
                if(!Resource||!Resource->ReadPixels(Out))return false;
                if(Ready(LastGroup,LastLocal))return Out.Num()==640*400;
                FPlatformProcess::Sleep(.015f);
            }
            return false;
        };
        TArray<FColor> Full,Bare,Turn,EmptyTurn;
        if(!Read(T+1,true,Full)||!Read(T+2,false,Bare)){Reason=TEXT("First-angle readback failed");return false;}
        Yaw+=67.;
        if(!Read(T+3,true,Turn)||!Read(T+4,false,EmptyTurn)){Reason=TEXT("Rotated readback failed");return false;}
        const auto PixelsApart=[](const FColor& A,const FColor& B){
            return FMath::Abs(int32(A.R)-int32(B.R))+FMath::Abs(int32(A.G)-int32(B.G))+FMath::Abs(int32(A.B)-int32(B.B))>24;
        };
        int32 SecondBody=0,BrightNeutral=0,Midtone=0,Olive=0;
        for(int32 I=0;I<Full.Num();++I)
        {
            const bool A=PixelsApart(Full[I],Bare[I]),B=PixelsApart(Turn[I],EmptyTurn[I]);
            BodyPixels+=int32(A);SecondBody+=int32(B);
            if((A||B)&&PixelsApart(Full[I],Turn[I]))++RotatedPixels;
            if(A)
            {
                const FColor C=Full[I];
                const int32 Lo=FMath::Min3<int32>(C.R,C.G,C.B),Hi=FMath::Max3<int32>(C.R,C.G,C.B);
                const int32 Y=(54*int32(C.R)+183*int32(C.G)+19*int32(C.B))>>8;
                BrightNeutral+=int32(Lo>=205&&Hi-Lo<25);
                Midtone+=int32(Y>=26&&Y<=195);
                Olive+=int32(int32(C.G)>int32(C.B)+4&&int32(C.R)>int32(C.B)+1);
            }
        }
        Body->SetVisibility(true);
        if(BodyPixels<5000||SecondBody<5000||RotatedPixels<2500){Reason=TEXT("Model or rotation not distinguishable in actual pixels");return false;}
        if(FParse::Param(FCommandLine::Get(),TEXT("FCUnitPreviewEvidence")))
        {
            for(auto& Pixel:Full)Pixel.A=255;
            TArray64<uint8> Encoded;
            FImageUtils::PNGCompressImageArray(640,400,Full,Encoded);
            const FString Dir=FPaths::Combine(FPaths::ProjectSavedDir(),TEXT("Automation/FrontlineUnitPreview"));
            if(!IFileManager::Get().MakeDirectory(*Dir,true)||!FFileHelper::SaveArrayToFile(Encoded,*FPaths::Combine(Dir,*FString::Printf(TEXT("Studio-%d-%d.png"),LastGroup,LastLocal))))
            {Reason=TEXT("Unable to write the requested PNG");return false;}
        }
        // This card's source palette is dark olive. Geometry-only differencing would
        // also accept a white plaster cast; keep the image even on a colour regression.
        UE_LOG(LogTemp,Display,TEXT("FC_CATALOG_PREVIEW_PAINT card=%d:%d model=%d bright_neutral=%d midtone=%d olive=%d"),
            LastGroup,LastLocal,BodyPixels,BrightNeutral,Midtone,Olive);
        if(LastGroup==4&&LastLocal==6&&(BrightNeutral*4>BodyPixels||Midtone*3<BodyPixels||Olive*12<BodyPixels))
        {Reason=TEXT("PZBTL 93 visible but expected olive paint and midtone detail are missing");return false;}
        return true;
    }
#endif

    FReply OnMouseButtonDown(const FGeometry&,const FPointerEvent& E) override
    {
        if(!Active)return FReply::Unhandled();
        if(E.GetEffectingButton()==EKeys::RightMouseButton){ResetView();return FReply::Handled();}
        if(E.GetEffectingButton()!=EKeys::LeftMouseButton)return FReply::Unhandled();
        return FReply::Handled().CaptureMouse(SharedThis(this));
    }
    FReply OnMouseMove(const FGeometry&,const FPointerEvent& E) override
    {
        if(!HasMouseCapture()||!E.IsMouseButtonDown(EKeys::LeftMouseButton))return FReply::Unhandled();
        const auto D=E.GetCursorDelta();Yaw=FMath::Fmod(Yaw+D.X*.45,360.);
        Pitch=FMath::Clamp(Pitch+D.Y*.28,4.,67.);bDirty=true;return FReply::Handled();
    }
    FReply OnMouseButtonUp(const FGeometry&,const FPointerEvent& E) override
    {
        if(E.GetEffectingButton()==EKeys::LeftMouseButton&&HasMouseCapture())return FReply::Handled().ReleaseMouseCapture();
        return FReply::Unhandled();
    }
    FReply OnMouseWheel(const FGeometry&,const FPointerEvent& E) override
    {
        if(!Active)return FReply::Unhandled();
        Zoom=FMath::Clamp(Zoom*FMath::Pow(.85,double(E.GetWheelDelta())),165.,535.);
        bDirty=true;return FReply::Handled();
    }
private:
    void ResetView(){Yaw=-135.;Pitch=15.;Zoom=342.;bDirty=true;}
    void Status(const TCHAR* T)
    {
        Active=false;bDirty=false;
        if(Body){Scene->RemoveComponent(Body);Body=nullptr;}
        Empty->SetText(FText::FromString(T)); Empty->SetVisibility(EVisibility::HitTestInvisible);
        Image->SetVisibility(EVisibility::Collapsed);Hint->SetVisibility(EVisibility::Collapsed);
    }
    UStaticMeshComponent* Primitive(UStaticMesh* Mesh,const FTransform& Pose)
    {
        auto* C=NewObject<UStaticMeshComponent>(GetTransientPackageAsObject(),NAME_None,RF_Transient);
        C->SetMobility(EComponentMobility::Movable);C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        C->SetCanEverAffectNavigation(false);if(Mesh)C->SetStaticMesh(Mesh);Scene->AddComponent(C,Pose);return C;
    }
    void InitStudio()
    {
        Scene=MakeUnique<FPreviewScene>(FPreviewScene::ConstructionValues().SetEditor(false)
            .SetCreatePhysicsScene(false).ShouldSimulatePhysics(false).SetTransactional(false)
            .SetForceMipsResident(false).AllowAudioPlayback(false).SetCreateDefaultLighting(false));
        // Two studio lights and one floor slab; no streaming levels, AI, gameplay, or ticking world.
        auto AddLight=[this](FRotator Angle,float Lux,FLinearColor Color){
            auto* Light=NewObject<UDirectionalLightComponent>(GetTransientPackageAsObject(),NAME_None,RF_Transient);
            Light->SetMobility(EComponentMobility::Movable);Light->SetIntensity(Lux);
            Light->SetLightColor(Color);Light->SetCastShadows(false);Scene->AddComponent(Light,FTransform(Angle));
        };
        // Empty studio, physically separate from the map: a matte deck, four concrete walls
        // and restrained bay marks. Engine Cube now ships with a WorldGrid material; explicitly
        // override it rather than instancing that grid and setting a nonexistent Color parameter.
        AddLight(FRotator(-46,-118,0),4.8f,FLinearColor(1.f,.94f,.82f));
        AddLight(FRotator(-22,115,0),2.4f,FLinearColor(.74f,.85f,1.f));
        AddLight(FRotator(-42,30,0),1.6f,FLinearColor(.86f,.91f,.92f));
        auto* Base=LoadObject<UMaterialInterface>(nullptr,TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
        if(UStaticMesh* Box=MeshAt(TEXT("/Engine/BasicShapes/Cube.Cube"));Box&&Base)
        {
            auto* Deck=UMaterialInstanceDynamic::Create(Base,GetTransientPackageAsObject());
            auto* Wall=UMaterialInstanceDynamic::Create(Base,GetTransientPackageAsObject());
            auto* Line=UMaterialInstanceDynamic::Create(Base,GetTransientPackageAsObject());
            Deck->SetVectorParameterValue(TEXT("Color"),FLinearColor(.062f,.071f,.058f));
            Wall->SetVectorParameterValue(TEXT("Color"),FLinearColor(.050f,.063f,.055f));
            Line->SetVectorParameterValue(TEXT("Color"),FLinearColor(.225f,.236f,.184f));
            auto Slab=[&](FVector Pos,FVector Scale,UMaterialInterface* Mat)
            {auto* C=Primitive(Box,FTransform(FRotator::ZeroRotator,Pos,Scale));C->SetMaterial(0,Mat);};
            Slab({0,0,-6.},{14.,14.,.10},Deck);
            for(double Side:{-1.,1.})
            {
                Slab({Side*695.,0,180.},{.1,14.,3.62},Wall);
                Slab({0,Side*695.,180.},{14.,.1,3.62},Wall);
                for(double Along:{-1.,1.})
                    Slab({Side*129.,Along*103.,-.89},{.63,.028,.002},Line);
            }
        }
        Capture=NewObject<USceneCaptureComponent2D>(GetTransientPackageAsObject(),NAME_None,RF_Transient);
        Capture->bCaptureEveryFrame=false;Capture->bCaptureOnMovement=false;
        Capture->FOVAngle=39.;Capture->CaptureSource=SCS_FinalColorLDR;
        Capture->PostProcessSettings.bOverride_AutoExposureMethod=true;
        Capture->PostProcessSettings.AutoExposureMethod=AEM_Manual;
        Capture->PostProcessSettings.bOverride_AutoExposureApplyPhysicalCameraExposure=true;
        Capture->PostProcessSettings.AutoExposureApplyPhysicalCameraExposure=false;
        Capture->ShowFlags.SetMotionBlur(false);Capture->ShowFlags.SetBloom(false);
        Capture->PostProcessSettings.bOverride_FilmGrainIntensity=true;
        Capture->PostProcessSettings.FilmGrainIntensity=0.f;
        Capture->PostProcessSettings.bOverride_VignetteIntensity=true;
        Capture->PostProcessSettings.VignetteIntensity=0.f;
        Capture->ShowFlags.SetGrain(false);Capture->ShowFlags.SetVignette(false);
        Capture->ShowFlags.SetEyeAdaptation(false);Capture->ShowFlags.SetLocalExposure(false);
        Capture->ShowFlags.SetTemporalAA(false);Capture->ShowFlags.SetAtmosphere(false);
        Capture->ShowFlags.SetFog(false);Capture->ShowFlags.SetDynamicShadows(false);
        Capture->ShowFlags.SetLumenGlobalIllumination(false);Capture->ShowFlags.SetLumenReflections(false);
        auto* RT=NewObject<UTextureRenderTarget2D>(Capture,NAME_None,RF_Transient);
        RT->RenderTargetFormat=RTF_RGBA8_SRGB;RT->ClearColor=FLinearColor(.025f,.035f,.03f,1);
        RT->InitAutoFormat(640,400);RT->UpdateResourceImmediate(true);
        Capture->TextureTarget=RT;Scene->AddComponent(Capture,FTransform::Identity);
        Brush.SetResourceObject(RT);
    }
    void Select()
    {
        if(LastGroup<0||LastLocal<0){Status(TEXT("Выберите карточку подразделения"));return;}
        if(!GEngine||!FApp::CanEverRender()){Status(TEXT("3D-просмотр недоступен без графического устройства"));return;}
        auto* Asset=RosterMesh(LastGroup,LastLocal);
        if(!Asset){Status(TEXT("MODEL_MISSING\n3D-модель этой карточки недоступна"));return;}
        const FBox B=Asset->GetBoundingBox();
        const double Span=B.GetSize().GetMax();
        if(!B.IsValid||!FMath::IsFinite(Span)||Span<=KINDA_SMALL_NUMBER){Status(TEXT("3D-модель не содержит геометрии"));return;}
        if(!Scene)InitStudio();
        const double K=205./Span;FocusHeight=FMath::Max(9.,B.GetExtent().Z*K);
        // Bind the mesh, transform and native material BEFORE registration, not to an already
        // registered empty primitive. This guarantees fresh bounds/proxy on every card switch.
        if(Body)Scene->RemoveComponent(Body);
        Body=NewObject<UStaticMeshComponent>(GetTransientPackageAsObject(),NAME_None,RF_Transient);
        Body->SetMobility(EComponentMobility::Movable);Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Body->SetCanEverAffectNavigation(false);Body->SetGenerateOverlapEvents(false);
        Body->SetCastShadow(false);Body->SetStaticMesh(Asset);Body->SetForcedLodModel(1);
        // Match AFCFullPortUnit: both the field remesh and original imported Rust art
        // carry the actual uniform/camouflage palette per vertex. Many imported glTF
        // instances only supply a white base colour (PZBTL 93 is one such model).
        if(auto* Paint=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Frontline/ShilnaFieldRevision/Units/M_SR_FieldPaint.M_SR_FieldPaint")))
            Body->SetMaterial(0,Paint);
        Scene->AddComponent(Body,FTransform(FRotator::ZeroRotator,
            FVector(-B.GetCenter().X*K,-B.GetCenter().Y*K,-B.Min.Z*K),FVector(K)));
        WarmCaptures=4;NextCapture=NextProxyRetry=0.;
        Empty->SetText(FText::FromString(TEXT("Загрузка модели…")));Empty->SetVisibility(EVisibility::HitTestInvisible);
        Image->SetVisibility(EVisibility::Collapsed);Hint->SetVisibility(EVisibility::Collapsed);
        Active=true;ResetView();
    }
    TAttribute<int32> Group,Local;
    TUniquePtr<FPreviewScene> Scene;
    // Components are owned/referenced by Scene; the capture holds the render target as a UPROPERTY.
    UStaticMeshComponent* Body=nullptr;
    USceneCaptureComponent2D* Capture=nullptr;
    FSlateBrush Brush;
    TSharedPtr<SStudioImage> Image;
    TSharedPtr<STextBlock> Empty,Hint;
    int32 LastGroup=MIN_int32,LastLocal=MIN_int32;
    bool Active=false,bDirty=false;
    int32 WarmCaptures=0;
    double NextCapture=0.,NextProxyRetry=0.,Yaw=-135.,Pitch=15.,Zoom=342.,FocusHeight=45.;
};
#if WITH_DEV_AUTOMATION_TESTS
TWeakPtr<SUnitStudio> CatalogStudioForEvidence;
#endif
}
TSharedRef<SWidget> MakeFCUnitPreview(TAttribute<int32> Group,TAttribute<int32> LocalCard)
{
    auto Studio=SNew(SUnitStudio).Group(MoveTemp(Group)).LocalCard(MoveTemp(LocalCard));
#if WITH_DEV_AUTOMATION_TESTS
    CatalogStudioForEvidence=Studio;
#endif
    return Studio;
}


#if WITH_DEV_AUTOMATION_TESTS
bool IsFCUnitPreviewReady(int32 Group,int32 LocalCard)
{auto Panel=CatalogStudioForEvidence.Pin();return Panel&&Panel->Ready(Group,LocalCard);}
bool SetFCUnitPreviewEvidenceBodyVisible(int32 Group,int32 LocalCard,bool bVisible)
{auto Panel=CatalogStudioForEvidence.Pin();return Panel&&Panel->SetEvidenceVisible(Group,LocalCard,bVisible);}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFCUnitPreviewGPU,"Frontline.Catalog.UnitPreviewGPU",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FFCUnitPreviewGPU::RunTest(const FString&)
{
    auto Panel=SNew(SUnitStudio).Group(4).LocalCard(6); // PZBTL 93, the first German tank in the actual catalog.
    FString Why;int32 Visible=0,Rotated=0;
    const bool Passed=Panel->Probe(Visible,Rotated,Why);
    if(!Passed)AddError(Why);
    AddInfo(FString::Printf(TEXT("FC_CATALOG_PREVIEW_RHI modelPixels=%d rotatedModelPixels=%d"),Visible,Rotated));
    return Passed;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFCUnitPreviewExpandedGPU,"Frontline.Catalog.ExpandedPreviewGPU",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FFCUnitPreviewExpandedGPU::RunTest(const FString&)
{
    int32 Group=0,Local=FCExpanded::Local(358);
    auto Panel=SNew(SUnitStudio)
        .Group(TAttribute<int32>::CreateLambda([&Group](){return Group;}))
        .LocalCard(TAttribute<int32>::CreateLambda([&Local](){return Local;}));
    bool Passed=true;
    for(int32 Id:{358,368,567})
    {
        Group=FCExpanded::Group(Id);Local=FCExpanded::Local(Id);
        FString Why;int32 Visible=0,Rotated=0;
        const bool Ok=Panel->Probe(Visible,Rotated,Why);
        if(!Ok)AddError(FString::Printf(TEXT("Expanded preview %d: %s"),Id,*Why));
        AddInfo(FString::Printf(TEXT("FC_CATALOG_EXPANDED_RHI card=%d modelPixels=%d rotatedModelPixels=%d"),Id,Visible,Rotated));
        Passed&=Ok;
        // A missing entry must clear all prior mesh/art, never reuse the preceding image.
        Local=70;
        Passed&=TestTrue(TEXT("Missing selected model clears previous studio image"),Panel->ProbeMissing());
    }
    return Passed&&!HasAnyErrors();
}
#endif
