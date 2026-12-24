#pragma once
#include <array>
#include <string_view>

namespace FCScenarioPreview
{
    struct ScenarioStats {std::string_view WorldId; int WidthMetres, HeightMetres, Objectives, Bridges; bool HasMetrics;};
    inline constexpr std::array<ScenarioStats,6> Stats={{
        {"alder_quay",118,93,3,2,true},
        {"orchard_rise",118,93,3,0,true},
        {"kiln_fields",118,93,3,0,true},
        {"port_village",0,0,0,0,false},
        {"shilna",236,177,11,0,true},
        {"atnya",236,118,0,0,true}
    }};
}
