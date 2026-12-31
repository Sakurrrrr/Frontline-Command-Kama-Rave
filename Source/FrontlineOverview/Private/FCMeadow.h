#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Engine/StaticMesh.h"
#include "FCAuthoredMap.h"
#include "FCShilnaWater.h"
#include "FCShilnaForestRules.h"
#include "FCBoardRoadResources.h"

// Local, transient scenery. Never register the patches with navigation, collision or visibility rules.
namespace FCMeadow {
inline UInstancedStaticMeshComponent* Batch(AActor& Owner,FLinearColor Color,bool Round){
    auto* Mesh=LoadObject<UStaticMesh>(nullptr,Round?TEXT("/Engine/BasicShapes/Sphere.Sphere"):TEXT("/Engine/BasicShapes/Cube.Cube"));
    auto* Base=LoadObject<UMaterialInterface>(nullptr,TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
    if(!Mesh||!Base)return nullptr;
    auto* Part=NewObject<UInstancedStaticMeshComponent>(&Owner,NAME_None,RF_Transient);
    Part->SetMobility(EComponentMobility::Movable);
    Part->SetCanEverAffectNavigation(false);Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Part->SetGenerateOverlapEvents(false);Part->SetCastShadow(false);Part->SetStaticMesh(Mesh);
    auto* Material=UMaterialInstanceDynamic::Create(Base,Part);
    if(Material){Material->SetVectorParameterValue(TEXT("Color"),Color);Part->SetMaterial(0,Material);}
    Owner.AddInstanceComponent(Part);
    return Part;
}
}
struct FFCMeadow {
    using BatchType=UInstancedStaticMeshComponent;
    TWeakObjectPtr<BatchType> Layers[5];
    TArray<FTransform> Pending[4];
    FIntPoint Built{MAX_int32,MAX_int32},Building{MAX_int32,MAX_int32};
    int32 Cursor=-1;
    double NextWind=0.,NextGarden=0.;
    bool Active=false,Attempted=false;
    void Init(AActor& Owner){
        Attempted=true;
        const FLinearColor Tints[]={{.13f,.19f,.044f},{.34f,.37f,.09f},{.88f,.58f,.11f},{.095f,.156f,.04f},{.034f,.046f,.043f}};
        for(int I=0;I<5;++I){
            auto* P=FCMeadow::Batch(Owner,Tints[I],I==3);
            if(!P)continue;
            P->SetAbsolute(true,true,true);P->RegisterComponent();
            Layers[I]=P;
        }
    }
    void Update(AActor& Owner,double X,double Y,double Range,double Now,TFunctionRef<bool(double,double,double&)> Floor){
        if(Range>1150.||Range<1.){
            if(Active){for(auto& L:Layers)if(L.IsValid())L->SetVisibility(false);Active=false;}
            return;
        }
        if(!Attempted)Init(Owner);
        if(!Active){Active=true;for(auto& L:Layers)if(L.IsValid())L->SetVisibility(true);}
        const double Scale=FCAuthoredMap::Scale(),Height=FMath::Max(.57,Scale);
        constexpr int N=15;
        constexpr double Cell=46.;
        const FIntPoint Target(FMath::FloorToInt(X/Cell),FMath::FloorToInt(Y/Cell));
        auto Far=[](FIntPoint A,FIntPoint B){return FMath::Abs(double(A.X)-B.X)>2||FMath::Abs(double(A.Y)-B.Y)>2;};
        if(Cursor<0&&Now>=NextGarden&&Far(Built,Target)){
            Cursor=0;Building=Target;NextGarden=Now+.24;
            for(auto& Set:Pending)Set.Reset();
        }
        if(Cursor>=0){
            const auto Lease=FCBoardRoadResources::MaskFor(FCAuthoredMap::Active());
            const auto M=Lease.Data().Data();
            const auto& D=FCAuthoredMap::Desc();
            auto Road=[&](double A,double B){
                if(!M.Width||!M.Height||FMath::Abs(A)>=D.X||FMath::Abs(B)>=D.Y)return false;
                const int32 Col=int32((A+D.X)*M.Width/(2*D.X)),Row=int32((B+D.Y)*M.Height/(2*D.Y));
                return FCBoardRoadMask::Bits(M,Row*M.Width+Col)!=0;
            };
            // Drip-feed terrain sampling and publish the completed footprint together.
            const int32 Last=FMath::Min(N*N,Cursor+24);
            for(;Cursor<Last;++Cursor){
                int32 I=Building.X+Cursor%N-N/2,J=Building.Y+Cursor/N-N/2;
                FRandomStream RNG(int32((uint32(I)*73856093u)^(uint32(J)*19349663u)));
                double A=(I+RNG.FRand())*Cell,B=(J+RNG.FRand())*Cell;
                const bool Woods=FCShilnaForestRules::ForestAt(A,B);
                const bool Verge=Road(A+17,B)||Road(A-17,B)||Road(A,B+17)||Road(A,B-17);
                const double Drift=FMath::Sin(A*.023+B*.011)+FMath::Cos(B*.037);
                const int Clusters=Verge?5:Woods?2:Drift>.15?4:2;
                for(int K=0;K<Clusters;++K){
                    double U=A+RNG.FRandRange(-17.f,17.f),V=B+RNG.FRandRange(-17.f,17.f);
                    if(FMath::Abs(U)>D.X-6||FMath::Abs(V)>D.Y-6||Road(U,V)||Road(U+3,V)||Road(U-3,V)||Road(U,V+3)||Road(U,V-3)||
                       !FCShilnaWater::CanStand({U,V},3.))continue;
                    double Z=0.;if(!Floor(U,V,Z)||!FMath::IsFinite(Z))continue;
                    const bool Hedge=(Verge||Woods)&&RNG.FRand()<.22;
                    if(Hedge){
                        for(int Jj=0;Jj<3;++Jj){
                            const double R=Height*(3.7+RNG.FRand()*3.);
                            Pending[3].Emplace(FRotator(0.,RNG.FRand()*180.,0.),FVector(U+(Jj-1)*R*.44,V,Z+R*.24),FVector(R*.012,R*.009,R*.008));
                        }
                    }
                    const int Tint=Woods||Drift<-.25?0:1;
                    const double H=Height*(1.1+RNG.FRand()*1.8);
                    const bool Bloom=!Woods&&(Verge||Drift>.5)&&RNG.FRand()<.47;
                    for(int Blade=0;Blade<7;++Blade){
                        const double Angle=RNG.FRand()*6.2831853;
                        const double Dx=FMath::Cos(Angle),Dy=FMath::Sin(Angle);
                        const double Len=H*(.75+RNG.FRand()*.6);
                        const FVector Stem(U+Dx*1.35,V+Dy*1.35,Z+.34*Len);
                        Pending[Tint].Emplace(FRotator(-19.,FMath::RadiansToDegrees(Angle),0.),Stem,FVector(.003,.004,Len*.011));
                        if(Bloom&&Blade<3)Pending[2].Emplace(FRotator(0.,Blade*43.,5.),Stem+FVector(Dx*.18*Len,Dy*.18*Len,Len*.51),FVector(.005,.005,.0032));
                    }
                }
            }
            if(Cursor==N*N){
                for(int I=0;I<4;++I)if(auto* Part=Layers[I].Get()){
                    Part->ClearInstances();Part->AddInstances(Pending[I],false,false,false);
                }
                Built=Building;Cursor=-1;
            }
        }
        if(Now<NextWind)return;
        NextWind=Now+.066;
        for(int I=0;I<3;++I)if(auto* Part=Layers[I].Get()){
            const double Wave=FMath::Sin(2.7*Now+(I==0?.45:0.))+.38*FMath::Sin(5.3*Now);
            Part->SetWorldLocation(FVector(Wave*(I==2?.21:.12)*Height,.038*Wave,0.));
        }
        if(auto* Birds=Layers[4].Get()){
            const auto& D=FCAuthoredMap::Desc();
            const double A=FMath::RoundToDouble(X/1800.)*1800.+550.*FMath::Sin(Now*.14);
            const double B=FMath::RoundToDouble(Y/1800.)*1800.+420.*FMath::Cos(Now*.14);
            TArray<FTransform> Wings;
            if(FMath::Abs(A)<D.X-120.&&FMath::Abs(B)<D.Y-120.){
                const double Heading=FMath::Atan2(-420.*FMath::Sin(Now*.14),550.*FMath::Cos(Now*.14));
                double Z=0.;
                if(Floor(A,B,Z))for(int I=0;I<5;++I){
                    const double Flap=FMath::Sin(Now*9.+I*1.47)*32.;
                    const FRotator Turn(0,FMath::RadiansToDegrees(Heading),0);
                    const FVector P=FVector(A,B,Z+130.+9.*FMath::Sin(Now+I))+Turn.RotateVector(FVector(-I*17.,(I%2?1.:-1.)*I*11.,0.));
                    for(int S:{-1,1}){
                        const FRotator Wing(0.,Turn.Yaw,Flap*S);
                        Wings.Emplace(Wing,P+Wing.RotateVector(FVector(0.,S*1.65,0)),FVector(.011,.035,.003));
                    }
                }
            }
            Birds->ClearInstances();Birds->AddInstances(Wings,false,false,false);
        }
    }
};