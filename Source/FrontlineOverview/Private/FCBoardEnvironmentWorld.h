#pragma once
#include "FCBoardEnvironment.h"
#include "Engine/World.h"
#include "UObject/Package.h"

namespace FCBoardEnvironment {
// The active UWorld is supplied by its owner. Do not rely on the last game
// initialized on this thread: split PIE sessions can be on different boards.
inline const Descriptor* ForWorld(const UWorld* W) {
    if(!W)return nullptr;
    const FString Name=W->GetPackage()->GetName();
    return FindPackage(TCHAR_TO_UTF8(*Name),W->WorldType==EWorldType::PIE);
}
}
