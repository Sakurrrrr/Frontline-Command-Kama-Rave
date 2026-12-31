#pragma once
#include "CoreMinimal.h"
#include "FCShilnaCombatCuePolicy.h"
#include "Subsystems/WorldSubsystem.h"
#include <array>
#include "FCShilnaCombatPresentation.generated.h"

class AHUD;
class AFCFullPortUnit;
class UTexture2D;
class APlayerController;
enum class EFCFullPortSide : uint8;

namespace FCShilnaCombatPresentation
{
    enum class EStyle : uint8 { Light=0,Repair=1,Heavy=2,Arc=3 };

    inline EStyle ForAction(int Role,bool Service)
    {
        return Service?EStyle::Repair:Role==3?EStyle::Arc:(Role==2||Role==7)?EStyle::Heavy:EStyle::Light;
    }

    // Gameplay has already resolved this fictional board action. These two permission
    // bits come independently from current local team visibility; never from the renderer.
    void Emit(UWorld* World,const FVector& From,const FVector& To,bool bOriginVisible,
              bool bImpactVisible,bool bScoredHit,EStyle Style);
    void DrawHUD(AHUD* HUD,APlayerController* PC,int32 W,int32 H);
}

// Compact caller form for an already-applied action (visibility 1=origin, 2=impact).
void EmitShilnaCombatCue(UWorld* World,const FVector& From,const FVector& To,EFCFullPortSide AttackerSide,
                         uint8 VisibilityMaskSnapshot,uint8 CosmeticKind);

UCLASS()
class UFCShilnaCombatPresentationSubsystem final : public UWorldSubsystem
{
    GENERATED_BODY()
public:
    void TraceVisible(AFCFullPortUnit& U);
    void Queue(const FVector& From,const FVector& To,uint8 Visibility,bool bScoredHit,
               FCShilnaCombatPresentation::EStyle Style);
    void Draw(AHUD* HUD,APlayerController* PC,int32 W,int32 H);
protected:
    virtual bool DoesSupportWorldType(EWorldType::Type Type) const override;
private:
    UPROPERTY(Transient) TObjectPtr<UTexture2D> Brush;
    bool bTriedBrush=false,bHasView=false;
    FVector Eye=FVector::ZeroVector,LookAxis=FVector::ForwardVector;
    UTexture2D* SoftBrush();
    struct FWake
    {
        TWeakObjectPtr<AFCFullPortUnit> Unit;
        FVector At=FVector::ZeroVector;
        double Born=0.,Length=0.,Drift=0.;
        int32 Role=0;
    };
    std::array<FWake,192> Wakes{};
    std::size_t NextWake=0;
    void DrawWakes(AHUD* HUD,APlayerController* PC,int32 Width,int32 Height);
    struct FCue
    {
        FVector Origin=FVector::ZeroVector,Impact=FVector::ZeroVector;
        double Born=0.,FirstPresentedAt=-1.;
        uint8 Visibility=0;
        bool bHit=false;
        FCShilnaCombatPresentation::EStyle Style=FCShilnaCombatPresentation::EStyle::Light;
    };
    std::array<FCue,FCShilnaCombatCuePolicy::Capacity> Cues{};
    std::size_t WriteIndex=0;
    double MostRecentEnd=-1.;
};
