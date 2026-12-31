#pragma once
#include "FCCombatCatalog.h"
#include "FCShilnaForestRules.h"
#include <cstdint>

namespace FCShilnaBoardPace
{
// Pure game balance, in cm of the 236 m miniature board per simulation second.
// Shared movement-only tempo: apply exactly once before terrain, march and queue handling.
inline constexpr double UnitMovementMultiplier=.5;
constexpr double MovementRate(double PreviousRate){return PreviousRate*UnitMovementMultiplier;}
inline constexpr double LegacyCruise=MovementRate(430.);
// Baseline crossing times; the half-speed tempo doubles the playable crossing times.
// Scout, foot, heavy, slow support, service, carrier, rotor, fast air.
inline constexpr double CrossingSeconds[] = {98., 232., 140., 159., 137., 108., 81., 28.75};
inline constexpr double Median[] = {86.5, 48.5, 43.5, 36.5, 52.5, 72.5, 97.5, 139.5};
// Same stable card order as FCCombatCatalog. Rust world.bin's speed field (336 cards),
// then data.rs HQ and seven sets of three extra game cards. No real equipment data.
inline constexpr std::uint8_t Authored[] = {
    93, 78, 77, 49, 48, 33, 38, 37, 36, 39, 38, 23, 49, 48, 47, 77,
    62, 61, 96, 95, 94, 146, 131, 130, 100, 85, 84, 56, 55, 54, 59, 44,
    43, 46, 45, 30, 56, 55, 54, 84, 83, 68, 103, 102, 101, 153, 138, 137,
    87, 86, 71, 43, 42, 41, 46, 45, 30, 33, 32, 31, 57, 42, 41, 71,
    70, 69, 104, 89, 88, 140, 139, 124, 94, 93, 92, 64, 49, 48, 53, 52,
    37, 40, 39, 38, 64, 63, 48, 78, 77, 76, 111, 96, 95, 147, 146, 145,
    81, 80, 79, 51, 50, 35, 40, 39, 38, 41, 26, 25, 51, 50, 49, 79,
    64, 63, 98, 97, 82, 134, 133, 132, 102, 87, 86, 58, 57, 42, 47, 46,
    45, 48, 47, 32, 58, 57, 56, 86, 71, 70, 105, 104, 103, 155, 140, 139,
    89, 88, 73, 45, 44, 43, 48, 33, 32, 35, 34, 33, 59, 44, 43, 73,
    72, 57, 92, 91, 90, 142, 141, 126, 96, 95, 80, 52, 51, 50, 55, 54,
    39, 42, 41, 40, 66, 51, 50, 80, 79, 78, 113, 98, 97, 149, 148, 133,
    83, 82, 81, 53, 38, 37, 42, 41, 40, 43, 28, 27, 53, 52, 37, 67,
    66, 65, 100, 99, 84, 136, 135, 134, 90, 89, 88, 60, 59, 44, 49, 48,
    47, 50, 35, 34, 60, 59, 58, 88, 73, 72, 107, 106, 91, 143, 142, 141,
    91, 76, 75, 47, 46, 45, 50, 35, 34, 37, 36, 21, 47, 46, 45, 75,
    74, 59, 94, 93, 92, 144, 129, 128, 98, 97, 82, 54, 53, 52, 57, 42,
    41, 44, 43, 42, 68, 53, 52, 82, 81, 66, 101, 100, 99, 151, 150, 135,
    85, 84, 83, 55, 40, 39, 44, 43, 28, 31, 30, 29, 55, 54, 39, 69,
    68, 67, 102, 87, 86, 138, 137, 136, 92, 91, 90, 62, 47, 46, 51, 50,
    49, 52, 37, 36, 62, 61, 46, 76, 75, 74, 109, 108, 93, 145, 144, 143,
    54, 94, 52, 81, 94, 52, 81, 94, 52, 81, 94, 52, 81, 94, 52, 81,
    94, 52, 81, 94, 52, 81,
    105,72,73,105,54,44,33,59,52,41,33,32,61,44,37,
    21,42,55,41,88,54,60,88,81,108,83,92,164,126,124,
    97,78,72,98,47,38,41,67,46,53,40,26,55,37,31,
    28,39,64,36,80,60,68,81,79,115,77,85,155,132,117,
    90,72,79,105,59,45,35,60,53,46,34,36,48,45,25,
    22,47,57,46,88,54,61,89,72,108,89,79,147,125,123,
    98,78,72,98,51,39,45,53,47,54,29,30,56,41,32,
    29,40,65,40,81,66,55,82,80,100,83,86,165,131,116,
    90,78,79,91,60,33,38,61,58,47,35,37,49,49,26,
    25,48,58,46,74,59,62,95,73,108,89,79,156,124,131,
    98,71,73,105,53,40,46,54,51,56,32,31,56,42,33,
    19,41,54,40,82,66,55,88,80,107,83,86,164,117,124,
    91,78,80,98,61,37,40,61,45,48,39,25,54,35,28,
    26,48,63,47,79,60,62,81,74,115,77,85,156,123,131,
};
static_assert(sizeof(Authored)/sizeof(*Authored)==FCCombatCatalog::CardCount);
static_assert(sizeof(CrossingSeconds)/sizeof(*CrossingSeconds)==8 && sizeof(Median)/sizeof(*Median)==8);

constexpr double CruiseById(int Id)
{
    const auto* Card=FCCombatCatalog::Find(Id);
    if(!Card) return MovementRate(FCShilnaForestRules::UEWidth / CrossingSeconds[5]);
    const int R=Card->Role;
    // Keep source-card variation inside the pace of its class. No dependence on FPS or terrain.
    const double Factor=1.+.50*(static_cast<double>(Authored[Id])/Median[R]-1.);
    return MovementRate((FCShilnaForestRules::UEWidth/CrossingSeconds[R])*Factor);
}

constexpr double Cruise(int Group, int Local)
{
    return CruiseById(FCCombatCatalog::StableCardId(Group,Local));
}

constexpr bool AllCardsBounded()
{
    for(int Group=0; Group<7; ++Group)
    for(int Local=0; Local<FCExpanded::Capacity; ++Local)
    {
        const int Id=FCCombatCatalog::StableCardId(Group,Local);
        if(Id<0)continue;
        if(Authored[Id]==0 || Cruise(Group,Local)<=0. || Cruise(Group,Local)>=(FCCombatCatalog::Cards[Id].Role==7?500.:LegacyCruise))return false;
    }
    return true;
}
static_assert(AllCardsBounded());
static_assert(Cruise(0,21)>LegacyCruise && Cruise(0,18)<LegacyCruise);
static_assert(Cruise(0,3)!=Cruise(0,4));
static_assert(Cruise(0,3)<Cruise(0,6) && Cruise(0,6)<Cruise(0,15) && Cruise(0,15)<Cruise(0,21));
}
