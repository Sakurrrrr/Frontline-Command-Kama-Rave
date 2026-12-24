#pragma once
#if !UE_BUILD_SHIPPING
#include "CoreMinimal.h"
#include "InputKeyEventArgs.h"
namespace FCRevisionSelectionQA
{
    // Only the two explicitly simulated LMB events see this virtual pointer.
    // The Windows cursor and normal input path never move or change.
    inline TOptional<FVector2D> InjectedClick;
    inline TOptional<bool> InjectedDeploymentCtrl;
    inline bool ReadDeploymentCtrl(const FInputKeyEventArgs& Args,bool Default)
    {
        if(Args.IsSimulatedInput()&&InjectedClick.IsSet()&&InjectedDeploymentCtrl.IsSet())
            return InjectedDeploymentCtrl.GetValue();
        return Default;
    }
    inline bool ReadClick(const FInputKeyEventArgs& Args,float& X,float& Y)
    {
        if(!Args.IsSimulatedInput() || !InjectedClick.IsSet())return false;
        X=InjectedClick->X;Y=InjectedClick->Y;return true;
    }
}
#endif