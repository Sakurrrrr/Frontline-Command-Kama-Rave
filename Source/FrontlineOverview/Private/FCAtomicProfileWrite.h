#pragma once
#include "CoreMinimal.h"
class USaveGame;
namespace FCAtomicProfileWrite {
    bool Save(USaveGame* Save,const FString& LocalSlot);
}
