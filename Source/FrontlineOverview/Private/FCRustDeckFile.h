#pragma once

#include "CoreMinimal.h"

namespace FCRustDeckFile
{
    enum class EResult { Read, Cancelled, Unavailable, DialogError, NotLocalText, TooLarge, ReadError };

    // No implicit path, file search, write, or retained path.
    EResult PickAndRead(void* ParentWindow, TArray<uint8>& Out);
}
