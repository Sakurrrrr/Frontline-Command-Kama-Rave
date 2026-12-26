// Current release: neither board has a reviewed, designer-designated road layer.
// The authoring export may replace this file after explicit review only.
// Declare immutable FCBoardRoadGraph::Node / Edge arrays for each reviewed board,
// then populate View{true, entryLimit, nodes, nodeCount, edges, edgeCount}.
// A draft/unavailable board must remain View{}.
inline constexpr FCBoardRoadGraph::View ReviewedShilna{};
inline constexpr FCBoardRoadGraph::View ReviewedAtnya{};
