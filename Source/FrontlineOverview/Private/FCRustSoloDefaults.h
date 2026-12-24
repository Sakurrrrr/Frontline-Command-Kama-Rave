#pragma once
#include "FCMenuModel.h"

namespace FCRustSoloDefaults {
inline FCMenu::Profile Make() {
    // All seven groups use the same Rust order, and all select their first slot by default.
    const std::array<FCMenu::Items,FCMenu::Slots> Presets{
        FCMenu::Items{1,4,7,10,3,13}, FCMenu::Items{24,2,4,15,20,12}, FCMenu::Items{0,27,5,31,21,37}};
    FCMenu::Profile P{};
    for(int G=0;G<FCMenu::Groups;++G) {
        P.Rows[G]=Presets;
        P.Selected[G]=0;
    }
    return P;
}
}
