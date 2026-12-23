// UNCLASSIFIED
// Copyright (c) 2026 Salt City Software
/** @file PartIndex.cpp */

#include "PartIndex.hpp"
#include "Scene.hpp"
#include <algorithm>
#include <unordered_map>

namespace ColorMapper
{
namespace
{
/** Compare endpoints exactly. Nearby shells and point contacts must stay separate. */
struct Edge
{
   QVector3D mA, mB;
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
   bool operator==(const Edge &aE) const
   {
      return mA == aE.mA && mB == aE.mB;
   }
};
struct EdgeHash
{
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
QBitArray PartIndex::select(const Scene &aScene, int aFace)
{
   const QVector<Face> &tFaces = aScene.mFaces;
   QBitArray tRegion;
   if (aFace >= 0 && aFace < tFaces.size())
   {
      const Face &tSeed = tFaces.at(aFace);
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
