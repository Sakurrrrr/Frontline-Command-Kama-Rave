// Empty until an offline virtual road-link layer has been independently
// reviewed. Raw road-presence rasters and draft link candidates are never
// included as active resources. Each activated board must provide sorted
// nonzero row-local runs with explicit reciprocal directional link bits and
// an approved connector radius in game cells.
inline constexpr FCBoardRoadMask::View ReviewedShilnaMask{};
inline constexpr FCBoardRoadMask::View ReviewedAtnyaMask{};
