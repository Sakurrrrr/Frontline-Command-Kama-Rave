#pragma once
#include "FCMatchRuntimeDeck.h"
#include "FCFullPortUnits.h"

// Call this from the authorized local game's existing deployment code instead of I%3.
// Original preview/paint role only; these opaque card IDs are not unit-stat definitions.
namespace FCMatch
{
    inline AFCFullPortUnit* TrySpawnSelectedToken(RuntimeDeck& Selected,UFCFullPortRosterComponent* Roster,
                                                  FVector2D Position,float FacingYaw)
    {
        if(!Roster)return nullptr;
        const auto CardId=Selected.Peek();
        if(!CardId)return nullptr;
        const auto Kind=AppearanceFor(*CardId);
        if(!Kind)return nullptr;
        const auto Role=*Kind==TokenAppearance::Scout?EFCFullPortRole::Scout
                      :*Kind==TokenAppearance::Guard?EFCFullPortRole::Guard:EFCFullPortRole::Carrier;
        AFCFullPortUnit* Spawned=Roster->SpawnToken(EFCFullPortSide::Player,Role,Position,FacingYaw);
        if(!Spawned)return nullptr; // Entry stays in reserve on a failed spawn.
        if(Selected.ConfirmSpawn(*CardId,Spawned->GetUnitId()))
        {
            Spawned->BindBoardCard(*CardId,Selected.DeckGroup());
            Spawned->ApplyRustUnitAppearance(Selected.DeckGroup(),*CardId);
            return Spawned;
        }
        Spawned->Destroy(); // Only this newly created staging token, never a pre-existing actor.
        return nullptr;
    }
}
