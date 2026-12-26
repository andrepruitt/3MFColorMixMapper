// UNCLASSIFIED
// Copyright (c) 2026 Salt City Software
//------------------------------------------------------------------------------
/**
 * @file PartIndex.hpp
 * @brief Declare the interface to identify connected painted surfaces for local edits.
 * @date 2026-12-25
 *
 * @details Adjacent triangles must share a qualifying edge. A common vertex by itself is insufficient
 *    to join two parts.
 *
 * @param None. Inputs are documented on the individual functions.
 *
 * @return No file-level return value.
 */
//------------------------------------------------------------------------------

#ifndef COLORMAPPER_PARTINDEX_HPP
#define COLORMAPPER_PARTINDEX_HPP

#include "Scene.hpp"

namespace ColorMapper
{
//------------------------------------------------------------------------------
/**
 * @brief Lazily index the last source and volume picked in the preview.
 *
 * @details The snapshot shares Qt's face storage until the mesh changes.
 *
 * @param None.
 *
 * @return Not applicable to a type declaration.
 */
//------------------------------------------------------------------------------
class PartIndex
{
public:
   //------------------------------------------------------------------------------
   /**
    * @brief Find the edge-connected region sharing the seed tool and volume.
    *
    * @details Join eligible edge neighbors before selecting the set containing the picked face.
    *
    * @param aScene Triangulated geometry.
    * @param aFace Triangle index.
    *
    * @return Face mask, or an empty array for an invalid seed or a shared paint leaf.
    */
   //------------------------------------------------------------------------------
   QBitArray select(const Scene &aScene, int aFace);

private:
   QVector<Face> mFaces;
   QVector<int> mLabels;
};
} // namespace ColorMapper

#endif // COLORMAPPER_PARTINDEX_HPP

// UNCLASSIFIED
