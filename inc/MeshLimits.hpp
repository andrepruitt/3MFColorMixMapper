// UNCLASSIFIED
// Copyright (c) 2026 Salt City Software
//------------------------------------------------------------------------------
/**
 * @file MeshLimits.hpp
 * @brief Declare the interface to bound mesh storage and preview expansion.
 * @date 2026-12-25
 *
 * @details A painted triangle may produce multiple visible faces. The packed visibility buffer has
 *    only 24 bits for their identifiers.
 *
 * @param None. Inputs are documented on the individual functions.
 *
 * @return No file-level return value.
 */
//------------------------------------------------------------------------------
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
