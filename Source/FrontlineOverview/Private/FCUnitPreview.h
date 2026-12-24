#pragma once
#include "CoreMinimal.h"
#include "Misc/Attribute.h"
class SWidget;

// Group 0..6. Local is the roster's local ID (including 48 = shared HQ), not a catalog row number.
// -1 means no selection. Bind stable view-model attributes; this widget owns its own transient studio.
TSharedRef<SWidget> MakeFCUnitPreview(TAttribute<int32> Group, TAttribute<int32> LocalCard);

#if WITH_DEV_AUTOMATION_TESTS
// Operate only on the real visible catalog instance; toggling does not change camera, selection or layout.
bool IsFCUnitPreviewReady(int32 Group,int32 LocalCard);
bool SetFCUnitPreviewEvidenceBodyVisible(int32 Group,int32 LocalCard,bool bVisible);
#endif