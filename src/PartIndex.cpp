// UNCLASSIFIED
// Copyright (c) 2026 Salt City Software
//------------------------------------------------------------------------------
/**
 * @file PartIndex.cpp
 * @brief Identify connected painted surfaces for local edits.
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

#include "PartIndex.hpp"
#include "Scene.hpp"
#include <algorithm>
#include <unordered_map>

namespace ColorMapper
{
namespace
{
//------------------------------------------------------------------------------
/**
 * @brief Compare endpoints exactly.
 *
 * @details Nearby shells and point contacts must stay separate.
 *
 * @param None.
 *
 * @return Not applicable to a type declaration.
 */
//------------------------------------------------------------------------------
struct Edge
{
   QVector3D mA, mB;

   //------------------------------------------------------------------------------
   /**
    * @brief Canonicalize the endpoint order so adjacent triangles can share a key.
    *
    * @details Normalize endpoint order so adjacent triangles can traverse their shared edge in
    *    opposite directions.
    *
    * @param aStart First endpoint in world coordinates.
    * @param aEnd Second endpoint in world coordinates.
    *
    * @return No value is returned by a constructor.
    */
   //------------------------------------------------------------------------------
   Edge(QVector3D aStart, QVector3D aEnd) : mA(aStart), mB(aEnd)
   {
      for (int tK = 0; tK < 3; ++tK)
      {
         if (mA[tK] != mB[tK])
         {
            if (mA[tK] > mB[tK])
            {
               std::swap(mA, mB);
            }
            break;
         }
      }
   }

   //------------------------------------------------------------------------------
   /**
    * @brief Compare canonical endpoints for exact edge identity.
    *
    * @details Both endpoints must agree before the edges are treated as neighbors.
    *
    * @param aE Other edge key.
    *
    * @return True if the two edges have identical endpoints.
    */
   //------------------------------------------------------------------------------
   bool operator==(const Edge &aE) const
   {
      return mA == aE.mA && mB == aE.mB;
   }
};

//------------------------------------------------------------------------------
/**
 * @brief Hash function consistent with the canonical edge comparison.
 *
 * @details The hash uses the same canonical endpoints as equality so a reversed edge reaches the same
 *    bucket.
 *
 * @param None.
 *
 * @return Not applicable to a type declaration.
 */
//------------------------------------------------------------------------------
struct EdgeHash
{
   //------------------------------------------------------------------------------
   /**
    * @brief Hash the canonical endpoints for the connectivity lookup.
    *
    * @details Treat both canonical endpoints as part of the key.
    *
    * @param aE Canonical edge key.
    *
    * @return Hash value of the edge.
    */
   //------------------------------------------------------------------------------
   size_t operator()(const Edge &aE) const
   {
      size_t tH = 0;
      for (int tI = 0; tI < 3; ++tI)
      {
         tH = tH * 16777619u ^ std::hash<float>()(aE.mA[tI]);
         tH = tH * 16777619u ^ std::hash<float>()(aE.mB[tI]);
      }
      return tH;
   }
};

//------------------------------------------------------------------------------
/**
 * @brief Follow component parents and shorten future lookups.
 *
 * @details Follow parent links to the representative of the connected set.
 *
 * @param aParent Disjoint-set links, updated during the search.
 * @param aI Starting face index.
 *
 * @return Representative face index.
 */
//------------------------------------------------------------------------------
int root(QVector<int> &aParent, int aI)
{
   while (aParent[aI] != aI)
   {
      aParent[aI] = aParent[aParent[aI]];
      aI = aParent[aI];
   }
   return aI;
}
} // namespace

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
QBitArray PartIndex::select(const Scene &aScene, int aFace)
{
   const QVector<Face> &tFaces = aScene.mFaces;
   QBitArray tRegion;
   if (aFace >= 0 && aFace < tFaces.size())
   {
      const Face &tSeed = tFaces.at(aFace);
      // A leaf override is written once to the shared mesh. Reject an ambiguous
      // pick here so a local edit cannot silently recolor every instance.
      int tCopies = 0;
      for (const Face &tF : tFaces)
      {
         if (tF.mLeaf == tSeed.mLeaf)
         {
            ++tCopies;
         }
      }
      if (tCopies == 1)
      {
         // A different scene or a seed outside the indexed tool/volume
         // invalidates the labels. Recheck shared paint leaves on every pick.
         if (mFaces.constData() != tFaces.constData() || mLabels.size() != tFaces.size() || mLabels.at(aFace) < 0)
         {
            mFaces = tFaces;
            mLabels.fill(-1, tFaces.size());
            std::unordered_map<Edge, int, EdgeHash> tEdges;
            for (int tI = 0; tI < tFaces.size(); ++tI)
            {
               const Face &tF = tFaces.at(tI);
               // An edge on a tool or volume boundary must not join the regions, even
               // when both triangles happen to display the same mapped RGB value.
               if (tF.mTool != tSeed.mTool || tF.mVolume != tSeed.mVolume)
               {
                  continue;
               }
               mLabels[tI] = tI;
               for (const Edge &tE : {Edge(tF.mA, tF.mB), Edge(tF.mB, tF.mC), Edge(tF.mC, tF.mA)})
               {
                  if (tE.mA == tE.mB)
                  {
                     continue;
                  }
                  const std::pair<std::unordered_map<Edge, int, EdgeHash>::iterator, bool> tHit =
                      tEdges.emplace(tE, tI);
                  if (!tHit.second)
                  {
                     int tOther = root(mLabels, tHit.first->second);
                     int tHere = root(mLabels, tI);
                     mLabels[tHere] = tOther;
                  }
               }
            }
            for (int tI = 0; tI < tFaces.size(); ++tI)
            {
               if (mLabels.at(tI) >= 0)
               {
                  mLabels[tI] = root(mLabels, tI);
               }
            }
         }
         const int tRoot = mLabels.at(aFace);
         tRegion.resize(tFaces.size());
         for (int tI = 0; tI < tFaces.size(); ++tI)
         {
            if (mLabels.at(tI) == tRoot)
            {
               tRegion.setBit(tI);
            }
         }
      }
   }
   return tRegion;
}
} // namespace ColorMapper

// UNCLASSIFIED
