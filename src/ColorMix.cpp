// UNCLASSIFIED
// Copyright (c) 2026 Salt City Software
//------------------------------------------------------------------------------
/**
 * @file ColorMix.cpp
 * @brief Choose physical spools and mixed colors for a source palette.
 * @date 2026-12-25
 *
 * @details Follow match() for the policy decisions and BlendSearch::improve() for the candidate
 *    search. The target is the editable source RGB value. Reusing an imported recipe can change its
 *    appearance when the same slot numbers contain different spools. Keep the printable fractions
 *    separate from the visibility weights. The mixer sees normalized, optically adjusted fractions for
 *    fixed blends. The saved recipe retains the actual component proportions so reloading does not
 *    apply the correction twice.
 *
 * @param None. Inputs are documented on the individual functions.
 *
 * @return No file-level return value.
 */
//------------------------------------------------------------------------------

#include "ColorMix.hpp"
#include <prusa_fdm_mixer.hpp>
#include <algorithm>
#include <limits>

namespace ColorMapper
{
namespace ColorMix
{
namespace Mixer = prusa_fdm_mixer;

//------------------------------------------------------------------------------
/**
 * @brief Predict the display color using the same optical weights as the recipe search.
 *
 * @details A gradient varies by height. A fixed blend uses the material visibility estimates supplied
 *    for its physical components.
 *
 * @param aMix Blend recipe.
 * @param aRack Physical slot colors.
 * @param aWeights Relative visibility by physical slot. Missing entries have unit weight.
 *
 * @return Predicted RGB color, or an invalid color if the recipe cannot be evaluated.
 */
//------------------------------------------------------------------------------
QColor preview(const QJsonObject &aMix, const Palette &aRack, const OpticalWeights &aWeights)
{
   const QJsonArray tParts = aMix.value("components").toArray();
   std::vector<Mixer::Part> tInput;
   double tTotal = 0;
   for (int tI = 0; tI < tParts.size(); ++tI)
   {
      const QJsonObject tPart = tParts.at(tI).toObject();
      const QColor tColor = aRack.value(tPart.value("extruder").toInt());
      if (!tColor.isValid())
      {
         return QColor();
      }
      double tWeight = tPart.value("ratio").toDouble();
      if (gradient(aMix))
      {
         // A gradient has positions instead of ratios. Give each stop the interval
         // between neighboring midpoints so the list can show one representative color.
         const double tAt = tPart.value("position").toDouble();
         const double tLeft = tI ? (tAt + tParts.at(tI - 1).toObject().value("position").toDouble()) / 2 : 0;
         const double tRight =
             tI + 1 < tParts.size() ? (tAt + tParts.at(tI + 1).toObject().value("position").toDouble()) / 2 : 1;
         tWeight = tRight - tLeft;
      }
      if (!gradient(aMix))
      {
         tWeight *= aWeights.value(tPart.value("extruder").toInt(), 1.0);
      }
      tInput.push_back({tColor.name().toStdString(), tWeight});
      tTotal += tWeight;
   }
   // Avoid normalizing a recipe whose components contributed no visible weight.
   if (tTotal <= 0)
   {
      return QColor();
   }
   for (Mixer::Part &tPart : tInput)
   {
      tPart.ratio /= tTotal;
   }
   const Mixer::RGB tRgb = Mixer::mix_rgb(tInput);
   return QColor(tRgb.r, tRgb.g, tRgb.b);
}

namespace
{
//------------------------------------------------------------------------------
/**
 * @brief One candidate serves all target colors.
 *
 * @details Prefer a simpler recipe on a tie.
 *
 * @param None.
 *
 * @return Not applicable to a type declaration.
 */
//------------------------------------------------------------------------------
struct Candidate
{
   Mixer::LAB mLab;
   int mFirst, mSecond, mThird, mA, mB;
   double mPenalty = 0;

   //------------------------------------------------------------------------------
   /**
    * @brief Recover the printable fractions before optical weighting.
    *
    * @details Keep recipe entries in spool order so the stored ratios refer to the intended physical
    *    slots.
    *
    * @param None.
    *
    * @return Two or three component records whose fractions sum to one.
    */
   //------------------------------------------------------------------------------
   QJsonArray components() const
   {
      QJsonArray tParts;
      tParts.append(QJsonObject{{"extruder", mFirst}, {"ratio", mA / 20.0}});
      tParts.append(QJsonObject{{"extruder", mSecond}, {"ratio", mB / 20.0}});
      if (mThird)
      {
         tParts.append(QJsonObject{{"extruder", mThird}, {"ratio", (20 - mA - mB) / 20.0}});
      }
      return tParts;
   }
};

//------------------------------------------------------------------------------
/**
 * @brief Enumerate distinct spool combinations on a five-percent grid.
 *
 * @details Search a finite grid of printable ratios. Work per candidate grows with the number of
 *    participating spools.
 *
 * @param aRack Physical slot colors indexed from one.
 * @param aPairsOnly Limit new recipes to two physical spools.
 * @param aWeights Relative visibility by physical slot. Missing entries have unit weight.
 *
 * @return Candidate colors and their printable recipe fractions.
 */
//------------------------------------------------------------------------------
QVector<Candidate> candidates(const Palette &aRack, const OpticalWeights &aWeights, bool aPairsOnly)
{
   // Identical RGB values can describe different filaments. Collapse a duplicate
   // only when its optical multiplier is also identical.
   QMap<QRgb, QList<double>> tSeen;
   QVector<int> tIds;
   QVector<std::string> tHex(aRack.size() + 1);
   for (int tI = 1; tI <= aRack.size(); ++tI)
   {
      const QColor tColor = aRack.value(tI);
      if (!tColor.isValid() || tSeen[tColor.rgb()].contains(aWeights.value(tI, 1.0)))
      {
         continue;
      }
      tIds.append(tI);
      tSeen[tColor.rgb()].append(aWeights.value(tI, 1.0));
      tHex[tI] = tColor.name().toStdString();
   }
   // Enumerate the available spool combinations only after filtering the rack.
   QVector<Candidate> tOptions;
   for (int tI : tIds)
   {
      for (int tJ : tIds)
      {
         if (tJ > tI)
         {
            for (int tA = 1; tA < 20; ++tA)
            {
               const double tFirst = tA * aWeights.value(tI, 1.0);
               const double tSecond = (20 - tA) * aWeights.value(tJ, 1.0);
               const double tSum = tFirst + tSecond;
               const Mixer::RGB tRgb = Mixer::mix_rgb({{tHex[tI], tFirst / tSum}, {tHex[tJ], tSecond / tSum}});
               tOptions.append(Candidate{Mixer::rgb_to_lab(tRgb), tI, tJ, 0, tA, 20 - tA});
            }
         }
      }
   }
   // Bound work on large feeder banks. Eight-spool racks use 5% increments.
   // In low-banding mode avoid introducing a third distinct stripe color.
   if (aPairsOnly)
   {
      return tOptions;
   }
   const int tStep = tIds.size() <= 10 ? 1 : tIds.size() <= 18 ? 2 : 4;
   for (int tI : tIds)
   {
      for (int tJ : tIds)
      {
         if (tJ > tI)
         {
            for (int tK : tIds)
            {
               if (tK > tJ)
               {
                  for (int tA = tStep; tA < 20; tA += tStep)
                  {
                     for (int tB = tStep; tA + tB < 20; tB += tStep)
                     {
                        const double tFirst = tA * aWeights.value(tI, 1.0);
                        const double tSecond = tB * aWeights.value(tJ, 1.0);
                        const double tThird = (20 - tA - tB) * aWeights.value(tK, 1.0);
                        const double tSum = tFirst + tSecond + tThird;
                        const Mixer::RGB tRgb = Mixer::mix_rgb(
                            {{tHex[tI], tFirst / tSum}, {tHex[tJ], tSecond / tSum}, {tHex[tK], tThird / tSum}});
                        tOptions.append(Candidate{Mixer::rgb_to_lab(tRgb), tI, tJ, tK, tA, tB});
                     }
                  }
               }
            }
         }
      }
   }
   return tOptions;
}

//------------------------------------------------------------------------------
/**
 * @brief Convert an RGB swatch for the mixer's Delta E comparison.
 *
 * @details Compare candidates and the target in the same perceptual space.
 *
 * @param aColor RGB color to compare.
 *
 * @return CIELAB coordinates of the swatch.
 */
//------------------------------------------------------------------------------
Mixer::LAB lab(const QColor &aColor)
{
   return Mixer::rgb_to_lab(Mixer::hex_to_rgb(aColor.name().toStdString()));
}

//------------------------------------------------------------------------------
/**
 * @brief Estimate how conspicuous individual filament stripes will be.
 * @details Weight each pair of spool colors by the chance of drawing different
 * layers from their print ratios. A small fixed cost favors a single spool
 * when the predicted improvement is marginal. This is a visual heuristic.
 * @param aMix Candidate or retained recipe, with relative layer counts.
 * @param aRack Physical spool colors.
 * @return Extra cost in the same scoring scale as the color difference.
 */
//------------------------------------------------------------------------------
double stripeCost(const QJsonObject &aMix, const Palette &aRack)
{
   if (gradient(aMix))
   {
      return 0; // Preserve intentional transitions along the build axis.
   }
   const QJsonArray tParts = aMix.value("components").toArray();
   double tTotal = 0, tContrast = 0;
   for (int tI = 0; tI < tParts.size(); ++tI)
   {
      const QJsonObject tA = tParts.at(tI).toObject();
      const double tShare = tA.value("ratio").toDouble();
      tTotal += tShare;
      const Mixer::LAB tColor = lab(aRack.value(tA.value("extruder").toInt()));
      for (int tJ = 0; tJ < tI; ++tJ)
      {
         const QJsonObject tB = tParts.at(tJ).toObject();
         const Mixer::LAB tOther = lab(aRack.value(tB.value("extruder").toInt()));
         tContrast += 2 * tShare * tB.value("ratio").toDouble() * Mixer::delta_e_2000(tColor, tOther);
      }
   }
   return tTotal > 0 ? 1.5 + .48 * tContrast / (tTotal * tTotal) : 0;
}

//------------------------------------------------------------------------------
/**
 * @brief Calculate candidate colors just once per Auto-match.
 *
 * @details The best permissible error is updated as candidates are visited, allowing a close imported
 *    blend to remain unchanged.
 *
 * @param None.
 *
 * @return Not applicable to a type declaration.
 */
//------------------------------------------------------------------------------
class BlendSearch
{
   QVector<Candidate> mTOptions;
   bool mTSearched = false;

public:
   //------------------------------------------------------------------------------
   /**
    * @brief Retain the imported blend unless a candidate improves its color error.
    *
    * @details A better candidate replaces the recipe and its error together.
    *
    * @param aTMix Recipe updated only on improvement.
    * @param aTLab Desired source color in CIELAB.
    * @param aRack Physical slot colors indexed from one.
    * @param aSmooth Include layer contrast when ranking recipes.
    * @param aWeights Relative visibility by physical slot. Missing entries have unit weight.
    *
    * @return Best color and stripe score found, or the maximum double without a usable blend.
    */
   //------------------------------------------------------------------------------
   double improve(QJsonObject &aTMix, const Mixer::LAB &aTLab, const Palette &aRack, const OpticalWeights &aWeights,
                  bool aSmooth = false)
   {

      const QColor tPrior = preview(aTMix, aRack, aWeights);
      double tBest = tPrior.isValid() ? Mixer::delta_e_2000(aTLab, lab(tPrior)) : std::numeric_limits<double>::max();
      if (aSmooth && tPrior.isValid())
      {
         tBest += stripeCost(aTMix, aRack);
      }
      if (tBest < 0.00001)
      {
         return tBest;
      }
      if (!mTSearched)
      {
         mTOptions = candidates(aRack, aWeights, aSmooth);
         if (aSmooth)
         {
            // The spool contrast is independent of the source color. Cache it once.
            for (Candidate &tOption : mTOptions)
            {
               tOption.mPenalty = stripeCost(QJsonObject{{"components", tOption.components()}}, aRack);
            }
         }
         mTSearched = true;
      }
      const Candidate *tWinner = nullptr;
      for (const Candidate &tOption : mTOptions)
      {
         const double tError = Mixer::delta_e_2000(aTLab, tOption.mLab) + tOption.mPenalty;
         if (tError + 1e-8 < tBest)
         {
            tBest = tError;
            tWinner = &tOption;
         }
      }
      if (tWinner)
      {
         aTMix["components"] = tWinner->components();
         aTMix["color"] = preview(aTMix, aRack, aWeights).name();
      }
      return tBest;
   }
};
} // namespace

//------------------------------------------------------------------------------
/**
 * @brief Fit imported blends to physical spools, retaining their source IDs and order.
 *
 * @details Use the target swatch to refit a recipe when its original physical spools are unavailable.
 *
 * @param aProject Project being processed.
 * @param aSource Editable source colors.
 * @param aRack Physical slot colors.
 * @param aCurrent Existing recipes.
 * @param aWeights Relative visibility by physical slot. Missing entries have unit weight.
 *
 * @return Recipes expressed in loaded printer colors.
 */
//------------------------------------------------------------------------------
QJsonArray fit(const Project &aProject, const Palette &aSource, const Palette &aRack, const QJsonArray &aCurrent,
               const OpticalWeights &aWeights)
{
   if (aProject.mMixes.isEmpty() || aRack.size() < 2 || aCurrent.size() + aRack.size() > Project::MaxDestinations)
   {
      return aCurrent;
   }
   QJsonArray tResult = aCurrent;
   BlendSearch tSearch;
   for (int tI = 0; tI < tResult.size(); ++tI)
   {
      QJsonObject tMix = tResult.at(tI).toObject();
      const int tId = tMix.value("id").toInt();
      const int tSourceIndex = indexOf(aProject.mMixes, tId);
      // Recipes created or edited manually have no imported ID.
      if (tSourceIndex < 0 || gradient(tMix))
      {
         continue;
      }
      const QColor tGoal = aSource.value(tId, aProject.mColors.value(tId));
      if (!tGoal.isValid())
      {
         continue;
      }
      tSearch.improve(tMix, lab(tGoal), aRack, aWeights);
      tResult[tI] = tMix;
   }
   return tResult;
}

//------------------------------------------------------------------------------
/**
 * @brief Retain manual and pinned recipes and reindex part assignments.
 *
 * @details Existing part overrides can still depend on recipes even when the whole-tool mapping
 *    changes.
 *
 * @param aPlan Proposed mapping, recipes and part overrides to update.
 * @param aCurrent Recipes before rematching.
 * @param aEdits Overrides keyed by one-based XML paint leaf.
 * @param aCount Number of physical slots.
 * @param aPhysical True to restrict the result to physical tools.
 *
 * @return None.
 */
//------------------------------------------------------------------------------
static void preserveAssignments(Plan &aPlan, const QJsonArray &aCurrent, const PartEdits &aEdits, int aCount,
                                bool aPhysical)
{
   // Keep manual recipes and part-specific references across changes of mode.
   // Source IDs identify generated recipes even after their slot number changes.
   QMap<int, int> tSlots;
   if (!aPhysical)
   {
      QSet<int> tPinned;
      for (int tTool : aEdits)
      {
         tPinned.insert(tTool);
      }
      for (int tI = 0; tI < aCurrent.size(); ++tI)
      {
         const QJsonObject tOld = aCurrent.at(tI).toObject();
         const int tSlot = aCount + tI + 1;
         if (!tOld.contains("id") || tPinned.contains(tSlot))
         {
            aPlan.mMixes.append(tOld);
            tSlots[tSlot] = aCount + aPlan.mMixes.size();
         }
      }
   }
   for (PartEdits::const_iterator tIt = aEdits.begin(); tIt != aEdits.end(); ++tIt)
   {
      const int tOld = tIt.value();
      if (tOld <= aCount)
      {
         aPlan.mEdits.insert(tIt.key(), tOld);
      }
      else if (!aPhysical)
      {
         aPlan.mEdits.insert(tIt.key(), tSlots.value(tOld));
      }
   }
}

//------------------------------------------------------------------------------
/**
 * @brief Visit imported blends before physical colors.
 *
 * @details Process imported recipes before filling gaps so their order remains recognizable.
 *
 * @param aProject Project receiving extracted metadata and tool references.
 * @param aSource Source palette indexed by original tool ID.
 *
 * @return Source IDs in stable processing order.
 */
//------------------------------------------------------------------------------
static QList<int> matchOrder(const Project &aProject, const Palette &aSource)
{
   // Visit imported blends before physical tools so V1..Vn stay in file order.
   QList<int> tOrder;
   for (const QJsonValue &tValue : aProject.mMixes)
   {
      const int tId = tValue.toObject().value("id").toInt();
      if (aSource.contains(tId))
      {
         tOrder.append(tId);
      }
   }
   for (int tId : aSource.keys())
   {
      if (!tOrder.contains(tId))
      {
         tOrder.append(tId);
      }
   }
   return tOrder;
}

//------------------------------------------------------------------------------
/**
 * @brief Find the closest enabled spool and its color distance.
 *
 * @details Use the physical rack as the baseline for deciding whether a new recipe is worthwhile.
 *
 * @param aLab Target color in CIELAB.
 * @param aRack Physical slot colors indexed from one.
 * @param aError Receives the winning Delta E 2000.
 *
 * @return One-based slot with the smallest color error.
 * @throws std::runtime_error If no permitted destination can be assigned.
 */
//------------------------------------------------------------------------------
static int nearestSpool(const Mixer::LAB &aLab, const Palette &aRack, double &aError)
{
   aError = std::numeric_limits<double>::max();
   int tTarget = 0;
   for (int tI = 1; tI <= aRack.size(); ++tI)
   {
      const QColor tSpool = aRack.value(tI);
      if (!tSpool.isValid())
      {
         continue;
      }
      const double tDistance = Mixer::delta_e_2000(aLab, lab(tSpool));
      if (tDistance < aError)
      {
         aError = tDistance;
         tTarget = tI;
      }
   }
   if (!tTarget)
   {
      throw std::runtime_error("Enable at least one loaded spool for Auto-match and set its color.");
   }
   return tTarget;
}

//------------------------------------------------------------------------------
/**
 * @brief Prefer an existing blend on ties and enforce the destination limit.
 *
 * @details The active matching policy determines whether a close physical match is sufficient.
 *
 * @param aPlan Proposed mapping, recipes and part overrides to update.
 * @param aId Source tool ID in the original file.
 * @param aLab Target color in CIELAB.
 * @param aRack Physical slot colors indexed from one.
 * @param aMix Proposed blend recipe.
 * @param aBlendError Color error of the proposed recipe.
 * @param aError Color error of the nearest physical spool.
 * @param aMode Policy for accepting virtual destinations.
 * @param aWeights Relative visibility by physical slot. Missing entries have unit weight.
 *
 * @return None.
 * @throws std::runtime_error If no permitted destination can be assigned.
 */
//------------------------------------------------------------------------------
static void chooseBlend(Plan &aPlan, int aId, const Mixer::LAB &aLab, const Palette &aRack, const QJsonObject &aMix,
                        double aBlendError, double aError, Mode aMode, const OpticalWeights &aWeights)
{
   int tBestSlot = 0;
   double tBest = aMode == Mode::All ? std::numeric_limits<double>::max() : aError;
   for (int tI = 0; tI < aPlan.mMixes.size(); ++tI)
   {
      const QJsonObject tExisting = aPlan.mMixes.at(tI).toObject();
      if (!preview(tExisting, aRack, aWeights).isValid() || (gradient(tExisting) && tExisting != aMix))
      {
         continue;
      }
      const double tDistance = Mixer::delta_e_2000(aLab, lab(preview(tExisting, aRack, aWeights))) +
                               (aMode == Mode::Smooth ? stripeCost(tExisting, aRack) : 0.);
      if (tDistance + 1e-8 < tBest)
      {
         tBest = tDistance;
         tBestSlot = aRack.size() + tI + 1;
      }
   }
   if (aBlendError + 1e-8 < tBest)
   {
      if (aRack.size() + aPlan.mMixes.size() >= Project::MaxDestinations)
      {
         throw std::runtime_error("Too many virtual tools. Try physical colors only.");
      }
      aPlan.mMixes.append(aMix);
      tBestSlot = aRack.size() + aPlan.mMixes.size();
   }
   if (tBestSlot)
   {
      aPlan.mMap[aId] = tBestSlot;
   }
   else if (aMode == Mode::All)
   {
      throw std::runtime_error("Load at least two distinct spool colors to create blends.");
   }
}

//------------------------------------------------------------------------------
/**
 * @brief Plan virtual and physical assignments together.
 *
 * @details Imported recipes are considered first so their relative order survives remapping.
 *    Accumulate all changes in a plan. Callers can then apply the result in one undo step.
 *
 * @param aProject Project being processed.
 * @param aSource Editable source colors.
 * @param aRack Physical slot colors.
 * @param aCurrent Existing recipes.
 * @param aEdits Per-leaf overrides.
 * @param aMode Virtual color policy.
 * @param aWeights Relative visibility by physical slot. Missing entries have unit weight.
 *
 * @return Assignment plan including virtual recipes and local overrides.
 * @throws std::runtime_error A source is unknown or the requested policy cannot produce a valid plan.
 */
//------------------------------------------------------------------------------
Plan match(const Project &aProject, const Palette &aSource, const Palette &aRack, const QJsonArray &aCurrent,
           const PartEdits &aEdits, Mode aMode, const OpticalWeights &aWeights)
{
   Plan tPlan;
   BlendSearch tSearch;
   const int tCount = aRack.size();
   const bool tPhysical = aMode == Mode::Physical;
   if (tCount < 1 || (aMode == Mode::All && tCount < 2))
   {
      throw std::runtime_error("All virtual colors requires at least two loaded spools.");
   }

   // Carry pinned assignments into the new numbering before considering new matches.
   preserveAssignments(tPlan, aCurrent, aEdits, tCount, tPhysical);

   const QList<int> tOrder = matchOrder(aProject, aSource);

   for (int tId : tOrder)
   {
      const QColor tGoal = aSource.value(tId);
      if (!tGoal.isValid())
      {
         throw std::runtime_error("Set each source color before matching.");
      }
      const Mixer::LAB tLab = lab(tGoal);
      double tError = 0;
      tPlan.mMap[tId] = nearestSpool(tLab, aRack, tError);
      // The tolerance is in Delta E 2000 units. A close physical match avoids
      // creating a blend in Needed mode. All mode deliberately continues.
      if (tPhysical || (aMode != Mode::All && (tError <= 2.0 || tCount < 2)))
      {
         continue;
      }

      const int tOriginal = indexOf(aProject.mMixes, tId);
      QJsonObject tMix = tOriginal >= 0 ? aProject.mMixes.at(tOriginal).toObject()
                                        : QJsonObject{{"kind", "fullspectrum"}, {"id", tId}};
      if (!valid(QJsonArray{tMix}, tCount) || !preview(tMix, aRack, aWeights).isValid())
      {
         tMix = QJsonObject{{"kind", "fullspectrum"}, {"id", tId}};
      }
      const double tBlendError = gradient(tMix) ? Mixer::delta_e_2000(tLab, lab(preview(tMix, aRack, aWeights)))
                                                : tSearch.improve(tMix, tLab, aRack, aWeights, aMode == Mode::Smooth);
      chooseBlend(tPlan, tId, tLab, aRack, tMix, tBlendError, tError, aMode, aWeights);
   }
   // Validate the completed batch before the caller can publish any of its assignments.
   if (!valid(tPlan.mMixes, tCount))
   {
      throw std::runtime_error("Invalid ColorMix recipe. Check your loaded spools.");
   }
   return tPlan;
}
} // namespace ColorMix
} // namespace ColorMapper

namespace ColorMapper
{
namespace ColorMix
{
//------------------------------------------------------------------------------
/**
 * @brief Distinguish a height-dependent gradient from a fixed-ratio blend.
 *
 * @details The recipe kind selects the interpretation of the component fields.
 *
 * @param aMix Blend recipe.
 *
 * @return True for a recipe with position-dependent mixing.
 */
//------------------------------------------------------------------------------
bool gradient(const QJsonObject &aMix)
{
   return aMix.value("kind") == "gradient";
}

//------------------------------------------------------------------------------
/**
 * @brief Locate an imported recipe using its source ID, even if its rack position changed.
 *
 * @details Imported identifiers may have gaps, so an ID is not necessarily its array position.
 *
 * @param aMixes Ordered virtual tool recipes.
 * @param aSource Source tool ID.
 *
 * @return Zero-based recipe index, or -1 when the source is absent.
 */
//------------------------------------------------------------------------------
int indexOf(const QJsonArray &aMixes, int aSource)
{
   int tIndex = -1;
   for (int tI = 0; tI < aMixes.size() && tIndex < 0; ++tI)
   {
      if (aMixes.at(tI).toObject().value("id").toInt() == aSource)
      {
         tIndex = tI;
      }
   }
   return tIndex;
}

//------------------------------------------------------------------------------
/**
 * @brief Check ratios or gradient stops and require two distinct tools.
 *
 * @details A component must point to an available physical tool. A virtual recipe cannot recursively
 *    reference another recipe.
 *
 * @param aParts Recipe component array.
 * @param aGradient True to check ordered positions instead of blend ratios.
 * @param aCount Number of physical slots.
 *
 * @return True when component IDs and weights form a usable recipe.
 */
//------------------------------------------------------------------------------
static bool validComponents(const QJsonArray &aParts, bool aGradient, int aCount)
{
   double tLast = -1;
   QSet<int> tSeen;
   for (const QJsonValue &tPart : aParts)
   {
      const QJsonObject tComponent = tPart.toObject();
      const int tId = tComponent.value("extruder").toInt();
      const double tWeight = tComponent.value(aGradient ? "position" : "ratio").toDouble(-1);
      if (tId < 1 || tId > aCount || tComponent.contains(aGradient ? "ratio" : "position") ||
          (aGradient ? (tWeight < 0 || tWeight > 1 || tWeight <= tLast)
                     : (tWeight <= 0 || tWeight > 100 || tSeen.contains(tId))))
      {
         return false;
      }
      tSeen.insert(tId);
      tLast = tWeight;
   }
   if (tSeen.size() < 2)
   {
      return false;
   }
   return true;
}

//------------------------------------------------------------------------------
/**
 * @brief Check recipe types, tool references, component weights and gradient bounds.
 *
 * @details Validate the whole list against the available tool address space before exposing it to the
 *    editor.
 *
 * @param aMixes Ordered virtual tool recipes.
 * @param aCount Number of physical tools before the virtual slots.
 *
 * @return True when all recipes fit the physical rack and destination limit.
 */
//------------------------------------------------------------------------------
bool valid(const QJsonArray &aMixes, int aCount)
{
   if (aCount + aMixes.size() > Project::MaxDestinations)
   {
      return false;
   }
   for (const QJsonValue &tValue : aMixes)
   {
      const QJsonObject tMix = tValue.toObject();
      const bool tGradient = gradient(tMix);
      const QJsonArray tParts = tMix.value("components").toArray();
      if (tParts.size() < 2 ||
          (!tGradient && (tParts.size() > 3 || tMix.value("kind").toString("fullspectrum") != "fullspectrum")))
      {
         return false;
      }
      if ((tMix.contains("minz") && !tMix.value("minz").isDouble()) ||
          (tMix.contains("maxz") && !tMix.value("maxz").isDouble()))
      {
         return false;
      }
      if (tMix.contains("minz") && tMix.contains("maxz") &&
          tMix.value("minz").toDouble() >= tMix.value("maxz").toDouble())
      {
         return false;
      }
      if (!validComponents(tParts, tGradient, aCount))
      {
         return false;
      }
   }
   return true;
}

//------------------------------------------------------------------------------
/**
 * @brief Append virtual swatches after the physical slots in recipe order.
 *
 * @details Physical slots occupy the first range of IDs and each following recipe contributes a
 *    swatch.
 *
 * @param aRack Physical slot colors.
 * @param aMixes Ordered virtual tool recipes.
 * @param aWeights Relative visibility by physical slot. Missing entries have unit weight.
 *
 * @return Physical rack followed by computed virtual colors.
 */
//------------------------------------------------------------------------------
Palette destinations(Palette aRack, const QJsonArray &aMixes, const OpticalWeights &aWeights)
{
   for (const QJsonValue &tValue : aMixes)
   {
      const QColor tColor = preview(tValue.toObject(), aRack, aWeights);
      aRack.insert(aRack.size() + 1, tColor);
   }
   return aRack;
}

//------------------------------------------------------------------------------
/**
 * @brief Build PrusaSlicer FullSpectrum v1 metadata with absolute one-based IDs.
 *
 * @details Write the physical rack separately so an imported recipe can be interpreted against its
 *    original materials.
 *
 * @param aRack Physical slot colors.
 * @param aMixes Ordered virtual tool recipes.
 * @param aWeights Relative visibility by physical slot. Missing entries have unit weight.
 *
 * @return Encoded Prusa ColorMix metadata.
 */
//------------------------------------------------------------------------------
QJsonObject encode(const Palette &aRack, const QJsonArray &aMixes, const OpticalWeights &aWeights)
{
   QJsonArray tPhysical, tVirtual;
   for (int tI = 1; tI <= aRack.size(); ++tI)
   {
      tPhysical.append(QJsonObject{{"id", tI}, {"color", aRack.value(tI).name().toUpper()}});
   }
   for (const QJsonValue &tValue : aMixes)
   {
      QJsonObject tMix = tValue.toObject();
      // A recipe may still carry the author’s source ID. On disk its destination
      // must follow the last physical slot of the selected printer.
      tMix["id"] = int(aRack.size() + tVirtual.size() + 1);
      QString tColor = preview(tMix, aRack, aWeights).name().toUpper();
      if (gradient(tMix))
      {
         tColor = "g";
         for (const QJsonValue &tPart : tMix.value("components").toArray())
         {
            const QJsonObject tStop = tPart.toObject();
            tColor += ":" + aRack.value(tStop.value("extruder").toInt()).name().toUpper() + "," +
                      QString::number(tStop.value("position").toDouble(), 'g', 15);
         }
      }
      tMix["color"] = tColor;
      tVirtual.append(tMix);
   }
   return QJsonObject{{"version", 1}, {"physical_extruders", tPhysical}, {"virtual_extruders", tVirtual}};
}

//------------------------------------------------------------------------------
/**
 * @brief Read Prusa virtual extruders into the project.
 *
 * @details Check the physical ID set before accepting components that refer to it.
 *
 * @param aProject Project being processed.
 * @param aBytes Serialized ColorMix configuration.
 *
 * @return None.
 * @throws std::runtime_error The metadata contains malformed recipes or inconsistent tool IDs.
 */
//------------------------------------------------------------------------------
void decode(Project &aProject, const QByteArray &aBytes)
{
   const QJsonObject tRoot = QJsonDocument::fromJson(aBytes).object();
   const QJsonArray tPhysical = tRoot.value("physical_extruders").toArray();
   const QJsonArray tVirtual = tRoot.value("virtual_extruders").toArray();
   if (tRoot.value("version").toInt() != 1 || tPhysical.isEmpty() || !tRoot.value("virtual_extruders").isArray() ||
       !valid(tVirtual, tPhysical.size()))
   {
      throw std::runtime_error("Unsupported or invalid Prusa ColorMix recipes.");
   }
   Palette tRack;
   // Reconstruct the physical rack first so recipe references can be resolved.
   for (const QJsonValue &tValue : tPhysical)
   {
      const int tId = tValue.toObject().value("id").toInt();
      if (tId < 1 || tId > tPhysical.size() || tRack.contains(tId))
      {
         throw std::runtime_error("Invalid ColorMix physical tool ID.");
      }
      QColor tColor(tValue.toObject().value("color").toString());
      tRack[tId] = tColor.isValid() ? tColor : aProject.mColors.value(tId);
      if (!aProject.mColors.value(tId).isValid())
      {
         aProject.mColors[tId] = tRack.value(tId);
      }
   }
   // Keep the recipe order supplied by the file when adding virtual swatches.
   for (const QJsonValue &tValue : tVirtual)
   {
      const QJsonObject tMix = tValue.toObject();
      const int tId = tMix.value("id").toInt();
      if (tId <= tRack.size() || tId > Project::MaxDestinations || indexOf(aProject.mMixes, tId) >= 0)
      {
         throw std::runtime_error("Invalid or duplicate ColorMix virtual tool ID.");
      }
      QColor tColor(tMix.value("color").toString());
      aProject.mColors[tId] = tColor.isValid() ? tColor : preview(tMix, tRack, aProject.mOptics.weights(tRack));
      for (const QJsonValue &tPart : tMix.value("components").toArray())
      {
         aProject.mMixInputs.insert(tPart.toObject().value("extruder").toInt());
      }
      aProject.mMixes.append(tMix);
   }
}
} // namespace ColorMix
} // namespace ColorMapper

// UNCLASSIFIED
