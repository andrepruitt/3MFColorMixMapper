// UNCLASSIFIED
// Copyright (c) 2026 Salt City Software
/** @file PartIndex.hpp */

#ifndef COLORMAPPER_PARTINDEX_HPP
#define COLORMAPPER_PARTINDEX_HPP

#include "Scene.hpp"

namespace ColorMapper
{
/** Lazily index the last source and volume picked in the preview.
 * The snapshot shares Qt's face storage until the mesh changes. */
class PartIndex
{
public:
   //------------------------------------------------------------------------------
   /**
    * @brief Find the edge-connected region sharing the seed tool and volume.
    *
    * @param aScene Triangulated geometry.
    * @param aFace Triangle index.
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
