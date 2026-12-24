#pragma once
#include "CoreMinimal.h"
#include "FCShilnaCombatCuePolicy.h"
#include "Subsystems/WorldSubsystem.h"
#include <array>
#include "FCShilnaCombatPresentation.generated.h"

class AHUD;
class APlayerController;
enum class EFCFullPortSide : uint8;

namespace FCShilnaCombatPresentation
{
    enum class EStyle : uint8 { Light=0,Repair=1,Heavy=2,Arc=3 };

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
    void Queue(const FVector& From,const FVector& To,uint8 Visibility,bool bScoredHit,
               FCShilnaCombatPresentation::EStyle Style);
    void Draw(AHUD* HUD,APlayerController* PC,int32 W,int32 H);
protected:
    virtual bool DoesSupportWorldType(EWorldType::Type Type) const override;
private:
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
