// UNCLASSIFIED
// Copyright (c) 2026 Salt City Software
/** @file MeshLimits.hpp */
#ifndef COLORMAPPER_MESHLIMITS_HPP
#define COLORMAPPER_MESHLIMITS_HPP

namespace ColorMapper
{
namespace MeshLimits
{
// Count source geometry separately from the paint leaves used for picking.
// One triangle with three different corner colors expands into four leaves.
constexpr int Triangles = 6000000;
constexpr int Vertices = 9000000;
constexpr int PreviewFaces = 12000000;
static_assert(PreviewFaces <= 0xffffff, "The renderer packs a one-based face ID into 24 bits.");
}
}
#endif
// UNCLASSIFIED
