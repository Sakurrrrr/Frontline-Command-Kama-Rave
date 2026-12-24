#pragma once
#include <array>
#include <string_view>

namespace FCRustRotorParts {
struct Entry { int PackedSlot; std::string_view Body, Rotor; };
inline constexpr std::array<Entry,42> Visuals={{
    {18,"SM_RustRotor_018_Body","SM_RustRotor_018_Rotor"},
    {19,"SM_RustRotor_019_Body","SM_RustRotor_019_Rotor"},
    {20,"SM_RustRotor_020_Body","SM_RustRotor_020_Rotor"},
    {42,"SM_RustRotor_042_Body","SM_RustRotor_042_Rotor"},
    {43,"SM_RustRotor_043_Body","SM_RustRotor_043_Rotor"},
    {44,"SM_RustRotor_044_Body","SM_RustRotor_019_Rotor"},
    {66,"SM_RustRotor_066_Body","SM_RustRotor_066_Rotor"},
    {67,"SM_RustRotor_067_Body","SM_RustRotor_067_Rotor"},
    {68,"SM_RustRotor_068_Body","SM_RustRotor_068_Rotor"},
    {90,"SM_RustRotor_090_Body","SM_RustRotor_066_Rotor"},
    {91,"SM_RustRotor_091_Body","SM_RustRotor_091_Rotor"},
    {92,"SM_RustRotor_092_Body","SM_RustRotor_066_Rotor"},
    {114,"SM_RustRotor_114_Body","SM_RustRotor_114_Rotor"},
    {115,"SM_RustRotor_115_Body","SM_RustRotor_115_Rotor"},
    {116,"SM_RustRotor_116_Body","SM_RustRotor_066_Rotor"},
    {138,"SM_RustRotor_138_Body","SM_RustRotor_138_Rotor"},
    {139,"SM_RustRotor_139_Body","SM_RustRotor_067_Rotor"},
    {140,"SM_RustRotor_140_Body","SM_RustRotor_140_Rotor"},
    {162,"SM_RustRotor_162_Body","SM_RustRotor_162_Rotor"},
    {163,"SM_RustRotor_163_Body","SM_RustRotor_163_Rotor"},
    {164,"SM_RustRotor_164_Body","SM_RustRotor_164_Rotor"},
    {186,"SM_RustRotor_186_Body","SM_RustRotor_186_Rotor"},
    {187,"SM_RustRotor_187_Body","SM_RustRotor_187_Rotor"},
    {188,"SM_RustRotor_188_Body","SM_RustRotor_163_Rotor"},
    {210,"SM_RustRotor_210_Body","SM_RustRotor_210_Rotor"},
    {211,"SM_RustRotor_211_Body","SM_RustRotor_211_Rotor"},
    {212,"SM_RustRotor_212_Body","SM_RustRotor_212_Rotor"},
    {234,"SM_RustRotor_234_Body","SM_RustRotor_234_Rotor"},
    {235,"SM_RustRotor_235_Body","SM_RustRotor_187_Rotor"},
    {236,"SM_RustRotor_236_Body","SM_RustRotor_211_Rotor"},
    {258,"SM_RustRotor_258_Body","SM_RustRotor_258_Rotor"},
    {259,"SM_RustRotor_259_Body","SM_RustRotor_259_Rotor"},
    {260,"SM_RustRotor_260_Body","SM_RustRotor_260_Rotor"},
    {282,"SM_RustRotor_282_Body","SM_RustRotor_282_Rotor"},
    {283,"SM_RustRotor_283_Body","SM_RustRotor_283_Rotor"},
    {284,"SM_RustRotor_284_Body","SM_RustRotor_260_Rotor"},
    {306,"SM_RustRotor_306_Body","SM_RustRotor_306_Rotor"},
    {307,"SM_RustRotor_307_Body","SM_RustRotor_067_Rotor"},
    {308,"SM_RustRotor_308_Body","SM_RustRotor_308_Rotor"},
    {330,"SM_RustRotor_330_Body","SM_RustRotor_066_Rotor"},
    {331,"SM_RustRotor_331_Body","SM_RustRotor_331_Rotor"},
    {332,"SM_RustRotor_332_Body","SM_RustRotor_308_Rotor"},
}};
inline constexpr const Entry* Find(int Group,int Local) {
    if(Group<0||Group>=7||Local<0||Local>=48||Local%24/3!=6)return nullptr;
    const int Slot=Group*48+Local;
    for(const auto& Item:Visuals)if(Item.PackedSlot==Slot)return &Item;
    return nullptr;
}
static_assert(Find(0,18)!=nullptr&&Find(6,44)!=nullptr&&Find(4,48)==nullptr);
static_assert(Find(0,18)->Body!=Find(0,18)->Rotor);
}
