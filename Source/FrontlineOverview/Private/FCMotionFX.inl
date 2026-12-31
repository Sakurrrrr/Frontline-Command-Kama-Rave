// Shared, bounded paint for all board views. No world emitters, tickers or collision queries.
UTexture2D* UFCShilnaCombatPresentationSubsystem::SoftBrush()
{
    if(!Brush&&!bTriedBrush){
        bTriedBrush=true;
        constexpr int32 N=FCMotionFX::TextureSide;
        TArray64<uint8> Bytes;
        Bytes.SetNumUninitialized(N*N*4);
        for(int32 Y=0;Y<N;++Y)for(int32 X=0;X<N;++X){
            const int32 I=(X+N*Y)*4;
            Bytes[I]=Bytes[I+1]=Bytes[I+2]=255;
            Bytes[I+3]=FCMotionFX::Puff(X,Y);
        }
        Brush=UTexture2D::CreateTransient(N,N,PF_B8G8R8A8,NAME_None,TConstArrayView64<uint8>(Bytes));
        if(Brush){Brush->NeverStream=true;Brush->UpdateResource();}
    }
    return Brush.Get();
}
void UFCShilnaCombatPresentationSubsystem::TraceVisible(AFCFullPortUnit& U)
{
    if(!bHasView||U.bFieldDepot||U.bSimulationPaused||U.IsHidden()||!U.Model||!U.Model->IsVisible()||
       U.CosmeticClock<U.NextTrail||U.CosmeticTravelMeters<=U.TrailDistance||U.UnitMotion.Throttle<.23)return;
    const int32 Role=U.MotionClass;
    const double Length=U.MotionSize*U.ModelScalePivot->GetComponentScale().Z;
    const FVector Center=U.Model->Bounds.Origin;
    const double D=FVector::Dist(Eye,Center);
    if(!FCMotionFX::CanTrace(Role,D,Length,U.UnitMotion.Throttle,true)||FVector::DotProduct(Center-Eye,LookAxis)<0.)return;
    U.NextTrail=U.CosmeticClock+FCMotionFX::Interval(Role);
    U.TrailDistance=U.CosmeticTravelMeters;
    const FVector Forward=U.Art->GetRightVector().GetSafeNormal2D();
    const FVector Right=FVector::CrossProduct(FVector::UpVector,Forward);
    const double Ground=Role==7?0.:U.Model->Bounds.BoxExtent.Z*.85;
    const bool Left=(NextWake%2)==0;
    const double Width=Role==7?.075:Role==1?.056:.16;
    FWake& W=Wakes[NextWake];NextWake=(NextWake+1)%Wakes.size();
    W.Unit=&U;
    W.At=Center-Length*(Role==1?.08:.41)*Forward+Right*Length*(Left?Width:-Width)-FVector(0.,0.,Ground);
    W.Born=U.CosmeticClock;W.Length=Length;W.Role=Role;
    W.Drift=Left?-1.:1.;
}
void UFCShilnaCombatPresentationSubsystem::DrawWakes(AHUD* HUD,APlayerController* PC,int32 Width,int32 Height)
{
    FRotator Lens;PC->GetPlayerViewPoint(Eye,Lens);LookAxis=Lens.Vector();bHasView=true;
    int32 Drawn=0;
    for(auto& W:Wakes){
        if(!W.Unit.IsValid())continue;
        const auto* U=W.Unit.Get();
        const double T=(U->CosmeticClock-W.Born)/FCMotionFX::Lifetime(W.Role);
        if(T<0.||T>=1.||U->IsHidden()||U->IsActorBeingDestroyed()||U->MotionClass!=W.Role||!U->Model||!U->Model->IsVisible()){
            W.Unit.Reset();continue;
        }
        if(Drawn>=112)continue;
        const auto Curve=FCMotionFX::Shape(T,W.Role);
        const FVector P=W.At+FVector(Curve.Drift,Curve.Drift*W.Drift,Curve.Rise)*W.Length;
        const double D=FVector::Dist(P,Eye);
        if(D<=.01||D>W.Length*135.)continue;
        FVector2D Pixel;
        if(!ToScreen(PC,P,Pixel)||Pixel.X<0.||Pixel.X>=Width||Pixel.Y<0.||Pixel.Y>=Height)continue;
        const double Radius=FMath::Min(.064*Height,Curve.Expansion*Height*W.Length/D);
        if(Radius<.84||Curve.Opacity<.012||!SoftBrush())continue;
        const auto Tint=W.Role==7?FLinearColor(.75f,.85f,1.f,Curve.Opacity):FLinearColor(.59f,.45f,.28f,Curve.Opacity);
        HUD->DrawTexture(Brush.Get(),Pixel.X-Radius,Pixel.Y-Radius,Radius*2.,Radius*2.,0,0,1,1,Tint);
        ++Drawn;
    }
}