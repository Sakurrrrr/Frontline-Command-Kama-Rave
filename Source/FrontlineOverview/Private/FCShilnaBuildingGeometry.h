#pragma once
#include "FCShilnaBuildingFoot.h"
#include "FCAuthoredMap.h"
namespace FCShilnaBuildingData {
// Shared by cursor/door selection and movement: one source of truth, one array.
inline constexpr Foot Rows[]={
#include "FCShilnaHomeData.inl"
};
inline constexpr Foot AtnyaRows[]={
#include "FCAtnyaHomeData.inl"
};
inline constexpr int HomeCount(FCAuthoredMap::Id M){return M==FCAuthoredMap::Id::Atnya?int(sizeof(AtnyaRows)/sizeof(AtnyaRows[0])):int(sizeof(Rows)/sizeof(Rows[0]));}
inline constexpr const Foot& HomeAt(FCAuthoredMap::Id M,int i){return M==FCAuthoredMap::Id::Atnya?AtnyaRows[i]:Rows[i];}
}
