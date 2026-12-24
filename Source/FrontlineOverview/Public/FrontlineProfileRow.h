#pragma once
#include "CoreMinimal.h"
#include "Engine/DataTable.h"
#include "FrontlineProfileRow.generated.h"

// Optional integration: copy to a game module, then build via UHT.
// "Name" in DataTable JSON is its row key, NOT a UPROPERTY.
USTRUCT(BlueprintType)
struct FFrontlineProfileRow : public FTableRowBase
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Profile")
    int32 GroupIndex = 0;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Profile")
    int32 SlotIndex = 0;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Profile")
    bool bSelected = false;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Profile")
    TArray<int32> ItemIds;
};
