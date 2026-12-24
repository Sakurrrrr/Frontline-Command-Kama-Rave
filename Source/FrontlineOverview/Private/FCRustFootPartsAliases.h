#pragma once
#include <array>
#include <cstddef>
#include <string_view>

namespace FCRustFootParts {
struct Entry { int PackedSlot; std::string_view Body, Left, Right; };
inline constexpr std::array<Entry,42> Foot={{
    {3,"SM_RustFoot_003_Body","SM_RustFoot_003_LeftLeg","SM_RustFoot_003_RightLeg"},
    {4,"SM_RustFoot_004_Body","SM_RustFoot_004_LeftLeg","SM_RustFoot_004_RightLeg"},
    {5,"SM_RustFoot_005_Body","SM_RustFoot_005_LeftLeg","SM_RustFoot_005_RightLeg"},
    {27,"SM_RustFoot_027_Body","SM_RustFoot_027_LeftLeg","SM_RustFoot_027_RightLeg"},
    {28,"SM_RustFoot_028_Body","SM_RustFoot_028_LeftLeg","SM_RustFoot_028_RightLeg"},
    {29,"SM_RustFoot_029_Body","SM_RustFoot_029_LeftLeg","SM_RustFoot_029_RightLeg"},
    {51,"SM_RustFoot_051_Body","SM_RustFoot_051_LeftLeg","SM_RustFoot_051_RightLeg"},
    {52,"SM_RustFoot_052_Body","SM_RustFoot_052_LeftLeg","SM_RustFoot_052_RightLeg"},
    {53,"SM_RustFoot_053_Body","SM_RustFoot_053_LeftLeg","SM_RustFoot_053_RightLeg"},
    {75,"SM_RustFoot_075_Body","SM_RustFoot_075_LeftLeg","SM_RustFoot_075_RightLeg"},
    {76,"SM_RustFoot_076_Body","SM_RustFoot_076_LeftLeg","SM_RustFoot_076_RightLeg"},
    {77,"SM_RustFoot_077_Body","SM_RustFoot_077_LeftLeg","SM_RustFoot_077_RightLeg"},
    {99,"SM_RustFoot_099_Body","SM_RustFoot_099_LeftLeg","SM_RustFoot_099_RightLeg"},
    {100,"SM_RustFoot_100_Body","SM_RustFoot_100_LeftLeg","SM_RustFoot_100_RightLeg"},
    {101,"SM_RustFoot_101_Body","SM_RustFoot_101_LeftLeg","SM_RustFoot_101_RightLeg"},
    {123,"SM_RustFoot_123_Body","SM_RustFoot_123_LeftLeg","SM_RustFoot_123_RightLeg"},
    {124,"SM_RustFoot_124_Body","SM_RustFoot_124_LeftLeg","SM_RustFoot_124_RightLeg"},
    {125,"SM_RustFoot_125_Body","SM_RustFoot_125_LeftLeg","SM_RustFoot_125_RightLeg"},
    {147,"SM_RustFoot_147_Body","SM_RustFoot_147_LeftLeg","SM_RustFoot_147_RightLeg"},
    {148,"SM_RustFoot_148_Body","SM_RustFoot_148_LeftLeg","SM_RustFoot_148_RightLeg"},
    {149,"SM_RustFoot_149_Body","SM_RustFoot_149_LeftLeg","SM_RustFoot_149_RightLeg"},
    {171,"SM_RustFoot_171_Body","SM_RustFoot_171_LeftLeg","SM_RustFoot_147_RightLeg"},
    {172,"SM_RustFoot_172_Body","SM_RustFoot_172_LeftLeg","SM_RustFoot_172_RightLeg"},
    {173,"SM_RustFoot_173_Body","SM_RustFoot_173_LeftLeg","SM_RustFoot_173_RightLeg"},
    {195,"SM_RustFoot_195_Body","SM_RustFoot_195_LeftLeg","SM_RustFoot_195_RightLeg"},
    {196,"SM_RustFoot_196_Body","SM_RustFoot_196_LeftLeg","SM_RustFoot_196_RightLeg"},
    {197,"SM_RustFoot_197_Body","SM_RustFoot_197_LeftLeg","SM_RustFoot_197_RightLeg"},
    {219,"SM_RustFoot_219_Body","SM_RustFoot_219_LeftLeg","SM_RustFoot_219_RightLeg"},
    {220,"SM_RustFoot_220_Body","SM_RustFoot_220_LeftLeg","SM_RustFoot_220_RightLeg"},
    {221,"SM_RustFoot_221_Body","SM_RustFoot_196_LeftLeg","SM_RustFoot_196_RightLeg"},
    {243,"SM_RustFoot_243_Body","SM_RustFoot_243_LeftLeg","SM_RustFoot_243_RightLeg"},
    {244,"SM_RustFoot_244_Body","SM_RustFoot_244_LeftLeg","SM_RustFoot_244_RightLeg"},
    {245,"SM_RustFoot_245_Body","SM_RustFoot_245_LeftLeg","SM_RustFoot_245_RightLeg"},
    {267,"SM_RustFoot_245_Body","SM_RustFoot_245_LeftLeg","SM_RustFoot_245_RightLeg"},
    {268,"SM_RustFoot_268_Body","SM_RustFoot_268_LeftLeg","SM_RustFoot_268_RightLeg"},
    {269,"SM_RustFoot_269_Body","SM_RustFoot_269_LeftLeg","SM_RustFoot_269_RightLeg"},
    {291,"SM_RustFoot_291_Body","SM_RustFoot_291_LeftLeg","SM_RustFoot_291_RightLeg"},
    {292,"SM_RustFoot_292_Body","SM_RustFoot_292_LeftLeg","SM_RustFoot_292_RightLeg"},
    {293,"SM_RustFoot_293_Body","SM_RustFoot_291_LeftLeg","SM_RustFoot_291_RightLeg"},
    {315,"SM_RustFoot_315_Body","SM_RustFoot_315_LeftLeg","SM_RustFoot_315_RightLeg"},
    {316,"SM_RustFoot_316_Body","SM_RustFoot_316_LeftLeg","SM_RustFoot_316_RightLeg"},
    {317,"SM_RustFoot_317_Body","SM_RustFoot_317_LeftLeg","SM_RustFoot_317_RightLeg"},
}};
inline constexpr const Entry* Find(int Group,int Local) {
    if(Group<0||Group>=7||Local<0||Local>=48||Local%24/3!=1)return nullptr;
    const int Slot=Group*48+Local;
    for(const auto& Item:Foot)if(Item.PackedSlot==Slot)return &Item;
    return nullptr;
}
static_assert(Foot.size()==42);
static_assert(Find(0,3)!=nullptr&&Find(6,29)!=nullptr&&Find(4,48)==nullptr);
static_assert(Find(0,3)->Body!=Find(0,3)->Left&&Find(0,3)->Left!=Find(0,3)->Right);
}
