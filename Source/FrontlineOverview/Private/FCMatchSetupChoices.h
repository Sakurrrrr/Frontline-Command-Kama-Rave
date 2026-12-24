#pragma once
#include "FCMatchContract.h"
namespace FCMatchSetupChoices {
enum class Field { Side,Difficulty,Rule,Minutes,Limit,Reserve };
inline constexpr Field Fields[]={Field::Side,Field::Difficulty,Field::Rule,Field::Minutes,Field::Limit,Field::Reserve};
inline constexpr int Count(Field F){return F==Field::Side||F==Field::Rule?2:3;}
inline int Selected(const FCMatch::Config& C,Field F){
    switch(F){
        case Field::Side:return FCMatch::Index(C.Human);
        case Field::Difficulty:return FCMatch::Index(C.AI);
        case Field::Rule:return FCMatch::Index(C.Rule);
        case Field::Minutes:return FCMatch::Find(FCMatch::MinutesChoices,C.Minutes);
        case Field::Limit:return FCMatch::Find(FCMatch::LimitChoices,C.Limit);
        case Field::Reserve:return FCMatch::Find(FCMatch::ReserveChoices,C.StartingReserve);
    }
    return -1;
}
inline bool Select(FCMatch::Config& C,Field F,int I){
    if(!FCMenu::Index(I,Count(F)))return false;
    switch(F){
        case Field::Side:C.Human=static_cast<FCMatch::Side>(I);return true;
        case Field::Difficulty:C.AI=static_cast<FCMatch::Difficulty>(I);return true;
        case Field::Rule:C.Rule=static_cast<FCMatch::Mode>(I);return true;
        case Field::Minutes:C.Minutes=FCMatch::MinutesChoices[I];return true;
        case Field::Limit:C.Limit=FCMatch::LimitChoices[I];return true;
        case Field::Reserve:C.StartingReserve=FCMatch::ReserveChoices[I];return true;
    }
    return false;
}
}