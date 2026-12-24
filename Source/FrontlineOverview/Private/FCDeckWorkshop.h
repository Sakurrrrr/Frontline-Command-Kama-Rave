#pragma once
#include "CoreMinimal.h"
#include "Widgets/SWidget.h"
namespace FCMenu { struct Editor; }
class SEditableTextBox;
// Owner retains the single in-memory editor and its existing atomic persistence/import path.
// The widget never writes the user's profile itself.
TSharedRef<SWidget> MakeFCDeckWorkshop(FCMenu::Editor& Editor,
    TFunction<void(int32)> ChangeGroup,TFunction<void(int32)> ChangeSlot,
    TFunction<void()> Save,TFunction<void()> Undo,TFunction<bool()> CanEdit,
    TFunction<FText()> Notice,TSharedPtr<SEditableTextBox>* OutSearch=nullptr);
