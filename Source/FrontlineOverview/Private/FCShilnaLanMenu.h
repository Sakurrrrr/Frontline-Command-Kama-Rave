#pragma once
#include "CoreMinimal.h"
#include "FCMatchContract.h"

class APlayerController;
class SWidget;

// The headquarters supplies its current choices at click time; it does not depend on
// replicated LAN actor types or own the network session.
TSharedRef<SWidget> MakeShilnaLanMenu(APlayerController* Owner, TFunction<FCMatch::Config()> ReadConfig, TFunction<FCMatch::DeckSnapshot()> ReadDeck);
