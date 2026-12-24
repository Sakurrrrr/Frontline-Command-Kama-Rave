#pragma once
#include "Internationalization/Text.h"

namespace FCRustRosterLabels
{
inline FText Name(int32 Index)
{
    static const FText Labels[]={
        NSLOCTEXT("FrontlineRustRoster","Group0","Татарстан"),
        NSLOCTEXT("FrontlineRustRoster","Group1","Украина"),
        NSLOCTEXT("FrontlineRustRoster","Group2","РФ"),
        NSLOCTEXT("FrontlineRustRoster","Group3","США"),
        NSLOCTEXT("FrontlineRustRoster","Group4","Германия"),
        NSLOCTEXT("FrontlineRustRoster","Group5","Франция"),
        NSLOCTEXT("FrontlineRustRoster","Group6","Польша")
    };
    return Index>=0&&Index<UE_ARRAY_COUNT(Labels)?Labels[Index]:FText::GetEmpty();
}
}
