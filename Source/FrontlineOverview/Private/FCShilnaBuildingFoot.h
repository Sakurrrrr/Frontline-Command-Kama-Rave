#pragma once
#include <cstdint>
// One shared geometry layout for the miniature board's authored structures.
namespace FCShilnaBuildingData {
struct Foot {float X,Y,HX,HY,Lo,Hi,C,S; std::int32_t Group,Node;};
}
