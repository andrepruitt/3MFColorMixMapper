// UNCLASSIFIED
// Copyright (c) 2026 Salt City Software
/**
 * @file ColorMatch.cpp
 * @brief Assign existing slots by color distance.
 *
 * This path compares OKLab colors and can optimize a one-to-one assignment across the entire palette.
 * ColorMix.cpp handles the separate problem of searching virtual blends with the mixer's Delta E 2000
 * metric. Changes to either cost function can affect which tools win close matches.
 */

#include "Project.hpp"
#include "Validation.hpp"
#include <cmath>
#include <algorithm>
#include <limits>

namespace ColorMapper
{
using Validation::require;
namespace
{
//------------------------------------------------------------------------------
/**
 * @brief Undo the sRGB transfer curve before conversion to OKLab.
 *
 * @param aChannel Normalized sRGB channel.
 * @return Linear intensity in the unit interval.
 */
//------------------------------------------------------------------------------
double linear(double aChannel)
{
   return aChannel <= 0.04045 ? aChannel / 12.92 : std::pow((aChannel + 0.055) / 1.055, 2.4);
}
/** Convert sRGB to Oklab for perceptual color matching. */
struct Lab
{
   double mL, mA, mB;

   //------------------------------------------------------------------------------
   /**
    * @brief Convert the swatch to OKLab for physical slot assignment.
    *
    * @param aColor RGB color to compare.
    */
   //------------------------------------------------------------------------------
   explicit Lab(QColor aColor)
   {
      double tR = linear(aColor.redF()), tG = linear(aColor.greenF()), tZ = linear(aColor.blueF());
      double tX = std::cbrt(.4122214708 * tR + .5363325363 * tG + .0514459929 * tZ);
      double tY = std::cbrt(.2119034982 * tR + .6806995451 * tG + .1073969566 * tZ);
      double tW = std::cbrt(.0883024619 * tR + .2817188376 * tG + .6299787005 * tZ);
      mL = .2104542553 * tX + .793617785 * tY - .0040720468 * tW;
      mA = 1.9779984951 * tX - 2.428592205 * tY + .4505937099 * tW;
      mB = .0259040371 * tX + .7827717662 * tY - .808675766 * tW;
   }

   //------------------------------------------------------------------------------
   /**
    * @brief Measure the cost of pairing two swatches.
    *
    * @param aT Candidate swatch in the same color space.
    * @return Euclidean distance in OKLab.
    */
   //------------------------------------------------------------------------------
   double distance(const Lab &aT) const
   {
      return std::sqrt((mL - aT.mL) * (mL - aT.mL) + (mA - aT.mA) * (mA - aT.mA) + (mB - aT.mB) * (mB - aT.mB));
   }
};
} // namespace
/** High source numbers are independent of physical printer positions. */
int Project::nearestTool(const QColor &aColor, const Palette &aRack)
{
   int tTool = 0;
   double tBest = 1e10;
   if (aColor.isValid())
   {
      const Lab tSource(aColor);
      for (int tI = 1; tI <= aRack.size(); ++tI)
      {
         if (!aRack.value(tI).isValid())
         {
            continue;
         }
         const double tDistance = tSource.distance(Lab(aRack.value(tI)));
         if (tDistance < tBest)
         {
            tBest = tDistance;
            tTool = tI;
         }
      }
   }
   return tTool;
}

/** With more sources than spools the same destination may be reused.
 * Otherwise retain the original minimum-cost one-to-one assignment. */
Mapping Project::match(const Palette &aSource, const Palette &aRack)
{
   require(!aRack.isEmpty() && aRack.size() <= MaxDestinations, "Invalid printer tool count.");
   if (aSource.size() > aRack.size())
   {
      Mapping tShared;
      for (int tI : aSource.keys())
      {
         const int tTarget = nearestTool(aSource.value(tI), aRack);
         require(tTarget > 0, QString("Set the color for source %1 before matching.").arg(tI));
         tShared.insert(tI, tTarget);
      }
      return tShared;
   }
   // Rectangular Hungarian assignment. Source IDs can be sparse. A dummy
   // column anchors each augmenting path. Avoid enumerating 2^N spool subsets.
   const QList<int> tSources = aSource.keys();
   QList<int> tTools;
   for (int tJ = 1; tJ <= aRack.size(); ++tJ)
   {
      if (aRack.value(tJ).isValid())
      {
         tTools.append(tJ);
      }
   }
   const int tN = tSources.size();
   const int tM = tTools.size();
   require(tN <= tM, "Not enough available tools.");
   QVector<QVector<double>> tCosts(tN + 1, QVector<double>(tM + 1));
   for (int tI = 1; tI <= tN; ++tI)
   {
      const int tSource = tSources.at(tI - 1);
      require(aSource.value(tSource).isValid(), "Click each unknown source color before matching.");
      const Lab tColor(aSource.value(tSource));
      for (int tJ = 1; tJ <= tM; ++tJ)
      {
         const int tTool = tTools.at(tJ - 1);
         // The small penalty favors preserving tool numbers on a color tie.
         // Rows are compact indices, so compare the original IDs here.
         tCosts[tI][tJ] = tColor.distance(Lab(aRack.value(tTool))) + (tSource == tTool ? 0 : 1e-10);
      }
   }

   // Row and column potentials let the search compare reduced costs.
   // Owner maps a column to its assigned row. Previous remembers the path
   // needed to reassign earlier matches when a cheaper free slot is found.
   QVector<double> tRow(tN + 1), tColumn(tM + 1);
   QVector<int> tOwner(tM + 1), tPrevious(tM + 1);
   for (int tI = 1; tI <= tN; ++tI)
   {
      tOwner[0] = tI;
      int tCurrent = 0;
      QVector<double> tSlack(tM + 1, 1e10);
      QVector<bool> tVisited(tM + 1, false);
      do
      {
         tVisited[tCurrent] = true;
         const int tSource = tOwner.at(tCurrent);
         int tNext = 0;
         for (int tJ = 1; tJ <= tM; ++tJ)
         {
            if (tVisited.at(tJ))
            {
               continue;
            }
            const double tGap = tCosts.at(tSource).at(tJ) - tRow.at(tSource) - tColumn.at(tJ);
            if (tGap < tSlack.at(tJ))
            {
               tSlack[tJ] = tGap;
               tPrevious[tJ] = tCurrent;
            }
            if (tSlack.at(tJ) < tSlack.at(tNext))
            {
               tNext = tJ;
            }
         }
         const double tDelta = tSlack.at(tNext);
         for (int tJ = 0; tJ <= tM; ++tJ)
         {
            if (tVisited.at(tJ))
            {
               tRow[tOwner.at(tJ)] += tDelta;
               tColumn[tJ] -= tDelta;
            }
            else
            {
               tSlack[tJ] -= tDelta;
            }
         }
         tCurrent = tNext;
      } while (tOwner.at(tCurrent));
      do
      {
         const int tPrior = tPrevious.at(tCurrent);
         tOwner[tCurrent] = tOwner.at(tPrior);
         tCurrent = tPrior;
      } while (tCurrent);
   }
   Mapping tResult;
   for (int tJ = 1; tJ <= tM; ++tJ)
   {
      if (tOwner.at(tJ))
      {
         tResult[tSources.at(tOwner.at(tJ) - 1)] = tTools.at(tJ - 1);
      }
   }
   return tResult;
}
} // namespace ColorMapper

// UNCLASSIFIED
