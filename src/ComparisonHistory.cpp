// UNCLASSIFIED
// Copyright (c) 2026 Salt City Software
//------------------------------------------------------------------------------
/**
 * @file ComparisonHistory.cpp
 * @brief Record reversible preview and printer edits.
 * @date 2026-12-25
 *
 * @details A rack resize can move the first virtual tool number. ConfigurationCommand captures related
 *    settings together so observers never see a new rack paired with old recipe indices. PartCommand
 *    stores ranges of changed leaf IDs instead of copying the mesh. QUndoStack calls redo() when a
 *    command is pushed. Construct the before and after values first and let the command apply the edit
 *    once.
 *
 * @param None. Inputs are documented on the individual functions.
 *
 * @return No file-level return value.
 */
//------------------------------------------------------------------------------

#include "Comparison.hpp"
#include <algorithm>

namespace ColorMapper
{
//------------------------------------------------------------------------------
/**
 * @brief Keep palette changes and any displaced assignments together in history.
 *
 * @details Qt containers share the old data until an actual change is needed.
 *
 * @param None.
 *
 * @return Not applicable to a type declaration.
 */
//------------------------------------------------------------------------------
class Comparison::ConfigurationCommand : public QUndoCommand
{
   //------------------------------------------------------------------------------
   /**
    * @brief Printer and mapping snapshot restored by the configuration command.
    *
    * @details The undo stack owns this snapshot. Qt containers defer copying their contents until one
    *    side is modified.
    *
    * @param None.
    *
    * @return Not applicable to a type declaration.
    */
   //------------------------------------------------------------------------------
   struct State
   {
      Palette mSource, mRack;
      Mapping mMap;
      PartEdits mEdits;
      PrinterProfiles mProfiles;
      QJsonArray mMixes;
      ColorMix::Mode mMode;
   };
   Comparison &mView;
   State mBefore, mAfter;

   //------------------------------------------------------------------------------
   /**
    * @brief Restore the command's value and notify observers after the update.
    *
    * @details Install all related values before notifying the UI so a slot number cannot temporarily
    *    refer to the wrong recipe.
    *
    * @param aState Snapshot to restore.
    *
    * @return None.
    */
   //------------------------------------------------------------------------------
   void apply(const State &aState)
   {
      mView.selectTool(0, false);
      mView.mSource = aState.mSource;
      mView.mRack = aState.mRack;
      mView.mMixes = aState.mMixes;
      mView.mMatchMode = aState.mMode;
      mView.mProfiles = aState.mProfiles;
      mView.mMap = aState.mMap;
      mView.mEdits = aState.mEdits;
      mView.refreshTargets();
      emit mView.configurationChanged();
      emit mView.mappingChanged();
   }

public:
   //------------------------------------------------------------------------------
   /**
    * @brief Capture both configurations and reconcile references if the rack size changes.
    *
    * @details Capture both the old and proposed states. Rack changes can move the first virtual ID.
    *
    * @param aView Comparison widget whose undo stack owns this command.
    * @param aSource New editable source colors.
    * @param aRack Physical slot colors indexed from one.
    * @param aProfiles New printer collection and active index.
    * @param aMixes Virtual recipes in output slot order.
    *
    * @return No value is returned by a constructor.
    */
   //------------------------------------------------------------------------------
   ConfigurationCommand(Comparison &aView, const Palette &aSource, const Palette &aRack,
                        const PrinterProfiles &aProfiles, const QJsonArray &aMixes)
       : QUndoCommand("colors and printer tools"), mView(aView),
         mBefore{aView.mSource, aView.mRack, aView.mMap, aView.mEdits, aView.mProfiles, aView.mMixes, aView.mMatchMode},
         mAfter{aSource, aRack, aView.mMap, aView.mEdits, aProfiles, aMixes, aView.mMatchMode}
   {
      if (aRack.size() != mBefore.mRack.size() || aMixes.size() != mBefore.mMixes.size())
      {
         for (int &tTarget : mAfter.mMap)
         {
            tTarget = translate(tTarget);
         }
         PartEdits::iterator tIt = mAfter.mEdits.begin();
         while (tIt != mAfter.mEdits.end())
         {
            tIt.value() = translate(tIt.value());
            if (!tIt.value())
            {
               tIt = mAfter.mEdits.erase(tIt);
            }
            else
            {
               ++tIt;
            }
         }
      }
   }

   //------------------------------------------------------------------------------
   /**
    * @brief Store the matching policy to restore on redo.
    *
    * @details A mode change and its recalculated mapping belong to one history step.
    *
    * @param aMode Policy for accepting virtual destinations.
    *
    * @return None.
    */
   //------------------------------------------------------------------------------
   void setMode(ColorMix::Mode aMode)
   {
      mAfter.mMode = aMode;
   }

   //------------------------------------------------------------------------------
   /**
    * @brief Replace the proposed assignments and leaf overrides before pushing the command.
    *
    * @details The plan already contains corrected per-part destinations. Do not run the search again
    *    on redo.
    *
    * @param aPlan Completed assignments and part overrides for redo.
    *
    * @return None.
    */
   //------------------------------------------------------------------------------
   void setPlan(const ColorMix::Plan &aPlan)
   {
      mAfter.mMap = aPlan.mMap;
      mAfter.mEdits = aPlan.mEdits;
   }

   //------------------------------------------------------------------------------
   /**
    * @brief Keep V1 on V1 when the number of physical slots changes.
    *
    * @details Keep relative recipe positions when a physical slot count changes.
    *
    * @param aTool One-based physical or virtual destination.
    *
    * @return Rebased destination number, or zero if that slot disappeared.
    */
   //------------------------------------------------------------------------------
   int translate(int aTool) const
   {
      const int tVirtual = aTool - mBefore.mRack.size();
      if (tVirtual > 0)
      {
         return tVirtual <= mAfter.mMixes.size() ? mAfter.mRack.size() + tVirtual : 0;
      }
      return aTool <= mAfter.mRack.size() ? aTool : 0;
   }

   //------------------------------------------------------------------------------
   /**
    * @brief Restore the state captured before this edit.
    *
    * @details Use the captured pre-edit snapshot rather than recomputing the old configuration.
    *
    * @param None.
    *
    * @return None.
    */
   //------------------------------------------------------------------------------
   void undo() override
   {
      apply(mBefore);
   }

   //------------------------------------------------------------------------------
   /**
    * @brief Apply the recorded result without rerunning the original user action.
    *
    * @details Qt also calls this method on the initial push.
    *
    * @param None.
    *
    * @return None.
    */
   //------------------------------------------------------------------------------
   void redo() override
   {
      apply(mAfter);
   }
};

//------------------------------------------------------------------------------
/**
 * @brief Use the same initial assignments when opening a plate and resetting it.
 *
 * @details Keep compatible source identities when they already correspond to available slots.
 *
 * @param aProject Project being processed.
 * @param aSources Source palette.
 * @param aRack Physical slot colors.
 * @param aMixes Ordered virtual tool recipes.
 * @param aWeights Relative visibility by physical slot. Missing entries have unit weight.
 *
 * @return Opening assignments for this project and rack.
 */
//------------------------------------------------------------------------------
Mapping Comparison::initialMapping(const Project &aProject, const Palette &aSources, const Palette &aRack,
                                   const QJsonArray &aMixes, const OpticalWeights &aWeights)
{
   const Palette tChoices = ColorMix::destinations(aRack, aMixes, aWeights);
   Mapping tMap;
   if (aProject.needsConversion())
   {
      Palette tKnown;
      for (int tId : aSources.keys())
      {
         if (aSources.value(tId).isValid())
         {
            tKnown[tId] = aSources.value(tId);
         }
      }
      if (!tKnown.isEmpty())
      {
         tMap = Project::match(tKnown, tChoices);
      }
      for (int tId : aSources.keys())
      {
         if (!tMap.contains(tId))
         {
            tMap.insert(tId, 0);
         }
      }
      return tMap;
   }
   // Fill remaining source assignments without disturbing the imported recipe order.
   for (int tId : aSources.keys())
   {
      const int tMix = ColorMix::indexOf(aProject.mMixes, tId);
      if (tMix >= 0)
      {
         tMap[tId] = tMix < aMixes.size() ? aRack.size() + tMix + 1 : 0;
      }
      else
      {
         tMap[tId] = tId <= aRack.size() ? tId : Project::nearestTool(aSources.value(tId), tChoices);
      }
   }
   return tMap;
}

//------------------------------------------------------------------------------
/**
 * @brief Assemble the source swatches used for a fresh mapping.
 *
 * @details Separate the initial display palette from any later swatch edits.
 *
 * @param aProject Project being processed.
 *
 * @return Initial source palette for a project reset.
 */
//------------------------------------------------------------------------------
Palette Comparison::openingColors(const Project &aProject) const
{
   const Palette tPreview = aProject.previewColors();
   Palette tSources;
   for (int tId : mSource.keys())
   {
      tSources[tId] = tPreview.value(tId);
   }
   return tSources;
}

//------------------------------------------------------------------------------
/**
 * @brief Restore the active plate using the current spool colors and tool count.
 *
 * @details Reset the mapping as one action so the user can restore intervening edits.
 *
 * @param aProject Project being processed.
 *
 * @return True if the reset changed the document and added an undo command.
 */
//------------------------------------------------------------------------------
bool Comparison::resetMapping(const Project &aProject)
{
   const Palette tSources = openingColors(aProject);
   ColorMix::Plan tPlan;
   tPlan.mMixes = ColorMix::fit(aProject, aProject.mColors, mRack, aProject.mMixes, optics());
   if (!ColorMix::valid(tPlan.mMixes, mRack.size()))
   {
      tPlan.mMixes = QJsonArray();
   }
   tPlan.mMap = initialMapping(aProject, tSources, mRack, tPlan.mMixes, optics());
   if (tSources == mSource && tPlan.mMap == mMap && tPlan.mMixes == mMixes && mEdits.isEmpty())
   {
      return false;
   }
   ConfigurationCommand *tCommand = new ConfigurationCommand(*this, tSources, mRack, mProfiles, tPlan.mMixes);
   tCommand->setPlan(tPlan);
   tCommand->setText("Reset mapping");
   // Pushing the command performs its first redo, so the edit is applied here.
   mHistory.push(tCommand);
   return true;
}

//------------------------------------------------------------------------------
/**
 * @brief Mask disabled spools for Auto-match while keeping absolute slot numbers.
 *
 * @details Use the configured spool colors as the baseline for the next search.
 *
 * @param aColors Colors currently loaded in the printer.
 * @param aProfiles Active profile and per-slot participation settings.
 *
 * @return Physical colors eligible for automatic matching.
 */
//------------------------------------------------------------------------------
static Palette matchingRack(const Palette &aColors, const PrinterProfiles &aProfiles)
{
   Palette tColors = aColors;
   if (!aProfiles.mPrinters.isEmpty())
   {
      const QJsonObject tDetails = aProfiles.mPrinters.at(aProfiles.mActive).mFilaments;
      for (int tId : tColors.keys())
      {
         if (!tDetails.value(QString::number(tId)).toObject().value("eligible").toBool(true))
         {
            tColors[tId] = QColor();
         }
      }
   }
   return tColors;
}

//------------------------------------------------------------------------------
/**
 * @brief Build the final result before changing the view.
 *
 * @details ColorMix::match reads imported recipes from the project. Empty overrides discard prior
 *    edits. Compute the replacement before touching history so a rejected match leaves the current
 *    document intact.
 *
 * @param aProject Project being processed.
 * @param aMode Virtual color policy.
 *
 * @return None.
 */
//------------------------------------------------------------------------------
void Comparison::resetAndMatch(const Project &aProject, ColorMix::Mode aMode)
{
   const Palette tSources = openingColors(aProject);
   const ColorMix::Plan tPlan =
       ColorMix::match(aProject, tSources, matchingRack(mRack, mProfiles), {}, {}, aMode, optics());
   ConfigurationCommand *tCommand = new ConfigurationCommand(*this, tSources, mRack, mProfiles, tPlan.mMixes);
   tCommand->setMode(aMode);
   tCommand->setPlan(tPlan);
   tCommand->setText("Change mode and auto-match");
   // Pushing the command performs its first redo, so the edit is applied here.
   mHistory.push(tCommand);
}

//------------------------------------------------------------------------------
/**
 * @brief The button reuses the current edits instead of resetting the plate.
 *
 * @details The current source palette may include user corrections to missing author colors.
 *
 * @param aProject Project being processed.
 * @param aSource Editable source colors.
 * @param aMode Virtual color policy.
 *
 * @return None.
 */
//------------------------------------------------------------------------------
void Comparison::autoMatch(const Project &aProject, const Palette &aSource, ColorMix::Mode aMode)
{
   const ColorMix::Plan tPlan =
       ColorMix::match(aProject, aSource, matchingRack(mRack, mProfiles), mMixes, mEdits, aMode, optics());
   if (tPlan.mMixes == mMixes && tPlan.mEdits == mEdits && tPlan.mMap == mMap)
   {
      return;
   }
   ConfigurationCommand *tCommand = new ConfigurationCommand(*this, mSource, mRack, mProfiles, tPlan.mMixes);
   tCommand->setMode(aMode);
   tCommand->setPlan(tPlan);
   tCommand->setText("Auto-match colors and ColorMix recipes");
   // Pushing the command performs its first redo, so the edit is applied here.
   mHistory.push(tCommand);
}

//------------------------------------------------------------------------------
/**
 * @brief Record the revised virtual tools and dependent assignments together.
 *
 * @details A virtual entry can affect several destinations and must be updated as one configuration.
 *
 * @param aMixes Ordered virtual tool recipes.
 *
 * @return None.
 */
//------------------------------------------------------------------------------
void Comparison::changeMixes(const QJsonArray &aMixes)
{
   if (aMixes != mMixes && ColorMix::valid(aMixes, mRack.size()))
   {
      ConfigurationCommand *tCommand = new ConfigurationCommand(*this, mSource, mRack, mProfiles, aMixes);
      tCommand->setText("ColorMix recipes");
      mHistory.push(tCommand);
   }
}

//------------------------------------------------------------------------------
/**
 * @brief Record palette and printer changes as one undo step.
 *
 * @details The profile owns both visible and inactive spools. Only visible ones enter the destination
 *    palette.
 *
 * @param aSource Editable source colors.
 * @param aProfiles Saved printers and active index.
 *
 * @return None.
 */
//------------------------------------------------------------------------------
void Comparison::configureProfiles(const Palette &aSource, const PrinterProfiles &aProfiles)
{
   const Palette tRack = aProfiles.mPrinters.at(aProfiles.mActive).rack();
   if (!(aProfiles == mProfiles) || aSource != mSource || tRack != mRack)
   {
      mHistory.push(new ConfigurationCommand(*this, aSource, tRack, aProfiles,
                                             ColorMix::valid(mMixes, tRack.size()) ? mMixes : QJsonArray()));
   }
}

//------------------------------------------------------------------------------
/**
 * @brief Update the editable source colors and physical rack.
 *
 * @details Changing rack capacity can invalidate recipes that refer to removed slots.
 *
 * @param aSource Editable source colors.
 * @param aRack Physical slot colors.
 *
 * @return None.
 */
//------------------------------------------------------------------------------
void Comparison::configure(const Palette &aSource, const Palette &aRack)
{
   if (!aRack.isEmpty() && aRack.size() <= Project::MaxTools && (aSource != mSource || aRack != mRack))
   {
      mHistory.push(new ConfigurationCommand(*this, aSource, aRack, mProfiles,
                                             ColorMix::valid(mMixes, aRack.size()) ? mMixes : QJsonArray()));
   }
}

//------------------------------------------------------------------------------
/**
 * @brief Capture the previous color, including the invalid "Set color" state.
 *
 * @details A command changes only one swatch. Auto-match remains a separate action.
 *
 * @param None.
 *
 * @return Not applicable to a type declaration.
 */
//------------------------------------------------------------------------------
class Comparison::ColorCommand : public QUndoCommand
{
   Comparison &mView;
   const int mTool;
   const bool mPrinter;
   const QColor mBefore, mAfter;

   //------------------------------------------------------------------------------
   /**
    * @brief Restore the command's value and notify observers after the update.
    *
    * @details Notify the palette observers after changing the stored swatch.
    *
    * @param aColor RGB color to compare.
    *
    * @return None.
    */
   //------------------------------------------------------------------------------
   void apply(const QColor &aColor)
   {
      Palette &tPalette = mPrinter ? mView.mRack : mView.mSource;
      tPalette[mTool] = aColor;
      if (mPrinter && !mView.mProfiles.mPrinters.isEmpty())
      {
         mView.mProfiles.mPrinters[mView.mProfiles.mActive].mColors[mTool] = aColor;
      }
      mView.mScoreDirty = true;
      mView.mColorsDirty = true;
      mView.update();
      emit mView.swatchChanged(mTool, mPrinter, aColor);
   }

public:
   //------------------------------------------------------------------------------
   /**
    * @brief Retain both swatches so undo does not reopen the color picker.
    *
    * @details Keep the palette side and tool number together because the two number ranges overlap.
    *
    * @param aView Comparison widget whose undo stack owns this command.
    * @param aTool Tool number in the edited palette.
    * @param aPrinter True for the physical rack, false for the source palette.
    * @param aOld Previous value.
    * @param aNew Replacement value.
    *
    * @return No value is returned by a constructor.
    */
   //------------------------------------------------------------------------------
   ColorCommand(Comparison &aView, int aTool, bool aPrinter, const QColor &aOld, const QColor &aNew)
       : QUndoCommand(QString(aPrinter ? "printer tool %1 color change" : "source tool %1 color change").arg(aTool)),
         mView(aView), mTool(aTool), mPrinter(aPrinter), mBefore(aOld), mAfter(aNew)
   {
   }

   //------------------------------------------------------------------------------
   /**
    * @brief Restore the state captured before this edit.
    *
    * @details Restore the previous swatch for this tool.
    *
    * @param None.
    *
    * @return None.
    */
   //------------------------------------------------------------------------------
   void undo() override
   {
      apply(mBefore);
   }

   //------------------------------------------------------------------------------
   /**
    * @brief Apply the recorded result without rerunning the original user action.
    *
    * @details Apply the chosen swatch without opening the color picker again.
    *
    * @param None.
    *
    * @return None.
    */
   //------------------------------------------------------------------------------
   void redo() override
   {
      apply(mAfter);
   }
};

//------------------------------------------------------------------------------
/**
 * @brief Record a single swatch edit in the undo history.
 *
 * @details Skip an unchanged swatch so it does not consume an undo step.
 *
 * @param aTool One-based tool ID.
 * @param aPrinter True for the printer side.
 * @param aColor Filament RGB value.
 *
 * @return None.
 */
//------------------------------------------------------------------------------
void Comparison::changeColor(int aTool, bool aPrinter, const QColor &aColor)
{
   const Palette &tPalette = aPrinter ? mRack : mSource;
   const QColor tOld = tPalette.value(aTool);
   // Canceling or confirming an unchanged RGB value must preserve redo.
   if (aColor.isValid() && tPalette.contains(aTool) && (!tOld.isValid() || tOld.rgb() != aColor.rgb()))
   {
      // Pushing the command performs its first redo, so the edit is applied here.
      mHistory.push(new ColorCommand(*this, aTool, aPrinter, tOld, QColor::fromRgb(aColor.rgb())));
   }
}

//------------------------------------------------------------------------------
/**
 * @brief Restore only known file colors on this plate.
 *
 * @details Start the macro lazily so pressing the button on an unchanged palette preserves redo
 *    history. Entries absent from the author's palette retain their current working value.
 *
 * @param aFileColors Original file palette.
 *
 * @return Number of source colors restored from the file.
 */
//------------------------------------------------------------------------------
int Comparison::restoreAuthorColors(const Palette &aFileColors)
{
   int tChanged = 0;
   const QList<int> tIds = mSource.keys();
   for (int tId : tIds)
   {
      const QColor tFile = aFileColors.value(tId);
      const QColor tCurrent = mSource.value(tId);
      if (tFile.isValid() && (!tCurrent.isValid() || tCurrent.rgb() != tFile.rgb()))
      {
         if (!tChanged)
         {
            mHistory.beginMacro("Restore author colors");
         }
         changeColor(tId, false, tFile);
         ++tChanged;
      }
   }
   if (tChanged)
   {
      mHistory.endMacro();
   }
   return tChanged;
}

//------------------------------------------------------------------------------
/**
 * @brief Store both mapping snapshots so Auto-match is a single action and redo never recomputes color
 *    distances.
 *
 * @details Local paint overrides and the current spool colors remain independent.
 *
 * @param None.
 *
 * @return Not applicable to a type declaration.
 */
//------------------------------------------------------------------------------
class Comparison::MappingCommand : public QUndoCommand
{
   Comparison &mView;
   const Mapping mBefore;
   const Mapping mAfter;

   //------------------------------------------------------------------------------
   /**
    * @brief Restore the command's value and notify observers after the update.
    *
    * @details Refresh color lookup after replacing the assignment table.
    *
    * @param aMap Complete whole-tool mapping to restore.
    *
    * @return None.
    */
   //------------------------------------------------------------------------------
   void apply(const Mapping &aMap)
   {
      mView.mMap = aMap;
      mView.mScoreDirty = true;
      mView.mColorsDirty = true;
      mView.update();
      emit mView.mappingChanged();
   }

public:
   //------------------------------------------------------------------------------
   /**
    * @brief Record a complete change to the source mapping.
    *
    * @details Keep the before and after mappings so a batch match can be reversed at once.
    *
    * @param aView Comparison widget whose undo stack owns this command.
    * @param aNew Replacement source-to-destination table.
    * @param aDescription Text shown in the undo menu.
    *
    * @return No value is returned by a constructor.
    */
   //------------------------------------------------------------------------------
   MappingCommand(Comparison &aView, const Mapping &aNew, const QString &aDescription)
       : QUndoCommand(aDescription), mView(aView), mBefore(aView.mMap), mAfter(aNew)
   {
   }

   //------------------------------------------------------------------------------
   /**
    * @brief Restore the state captured before this edit.
    *
    * @details Restore the source defaults saved before the change.
    *
    * @param None.
    *
    * @return None.
    */
   //------------------------------------------------------------------------------
   void undo() override
   {
      apply(mBefore);
   }

   //------------------------------------------------------------------------------
   /**
    * @brief Apply the recorded result without rerunning the original user action.
    *
    * @details Replay the stored destinations without running a new match.
    *
    * @param None.
    *
    * @return None.
    */
   //------------------------------------------------------------------------------
   void redo() override
   {
      apply(mAfter);
   }
};

//------------------------------------------------------------------------------
/**
 * @brief Record a replacement assignment table as one undo step.
 *
 * @details Compare the proposed mapping with the current one before pushing a command.
 *
 * @param aNew Revised assignment table.
 * @param aDescription Undo history label.
 *
 * @return None.
 */
//------------------------------------------------------------------------------
void Comparison::changeMapping(const Mapping &aNew, const QString &aDescription)
{
   // A no-op must preserve the redo branch.
   if (aNew != mMap)
   {
      // Pushing the command performs its first redo, so the edit is applied here.
      mHistory.push(new MappingCommand(*this, aNew, aDescription));
   }
}

//------------------------------------------------------------------------------
/**
 * @brief One user action, stored as ranges of changed paint leaves.
 *
 * @details Zero means follow the current source dropdown, even if it changed after the edit.
 *
 * @param None.
 *
 * @return Not applicable to a type declaration.
 */
//------------------------------------------------------------------------------
class Comparison::PartCommand : public QUndoCommand
{
   //------------------------------------------------------------------------------
   /**
    * @brief Consecutive paint leaves represented by one undo record.
    *
    * @details Consecutive IDs reduce the storage required for edits on densely painted parts.
    *
    * @param None.
    *
    * @return Not applicable to a type declaration.
    */
   //------------------------------------------------------------------------------
   struct Range
   {
      int mFirst, mLast, mBefore, mAfter;
   };
   Comparison &mView;
   QVector<Range> mRanges;

   //------------------------------------------------------------------------------
   /**
    * @brief Restore the command's value and notify observers after the update.
    *
    * @details Expand saved leaf ranges only when the command is replayed.
    *
    * @param aForward True for redo or false for undo.
    *
    * @return None.
    */
   //------------------------------------------------------------------------------
   void apply(bool aForward)
   {
      for (const Range &tRange : mRanges)
      {
         const int tTool = aForward ? tRange.mAfter : tRange.mBefore;
         for (int tI = tRange.mFirst; tI <= tRange.mLast; ++tI)
         {
            if (tTool)
            {
               mView.mEdits.insert(tI, tTool);
            }
            else
            {
               mView.mEdits.remove(tI);
            }
         }
      }
      mView.refreshTargets();
   }

public:
   //------------------------------------------------------------------------------
   /**
    * @brief Capture only the leaf ranges whose effective overrides change.
    *
    * @details Record changed regions instead of copying all triangles into the undo stack.
    *
    * @param aView Comparison widget whose undo stack owns this command.
    * @param aTarget New destination, or zero to remove overrides.
    *
    * @return No value is returned by a constructor.
    */
   //------------------------------------------------------------------------------
   explicit PartCommand(Comparison &aView, int aTarget) : mView(aView)
   {
      setText(aTarget ? QString("part assignment to T%1").arg(aTarget) : QString("reset of all part assignments"));
      for (int tI = 0; tI < aView.mScene.mFaces.size(); ++tI)
      {
         if (aTarget && !aView.mPart.testBit(tI))
         {
            continue;
         }
         const Face &tF = aView.mScene.mFaces.at(tI);
         const int tOld = aView.mEdits.value(tF.mLeaf);
         // An assignment equal to the whole-tool mapping removes the override.
         // This lets the part follow later whole-tool edits again.
         const int tNew = aTarget == aView.mMap.value(tF.mTool) ? 0 : aTarget;
         if (tOld == tNew)
         {
            continue;
         }
         // Contiguous IDs can share an undo record only when both the old and
         // new overrides agree. A common destination alone loses undo information.
         if (!mRanges.isEmpty() && mRanges.last().mLast + 1 == tF.mLeaf && mRanges.last().mBefore == tOld &&
             mRanges.last().mAfter == tNew)
         {
            mRanges.last().mLast = tF.mLeaf;
         }
         else
         {
            mRanges.append(Range{tF.mLeaf, tF.mLeaf, tOld, tNew});
         }
      }
   }

   //------------------------------------------------------------------------------
   /**
    * @brief Check whether any ranges would change.
    *
    * @details A selection already using the requested destination needs no history entry.
    *
    * @param None.
    *
    * @return True if the command can be discarded.
    */
   //------------------------------------------------------------------------------
   bool empty() const
   {
      return mRanges.isEmpty();
   }

   //------------------------------------------------------------------------------
   /**
    * @brief Restore the state captured before this edit.
    *
    * @details Restore the previous local values, including leaves with no override.
    *
    * @param None.
    *
    * @return None.
    */
   //------------------------------------------------------------------------------
   void undo() override
   {
      apply(false);
   }

   //------------------------------------------------------------------------------
   /**
    * @brief Apply the recorded result without rerunning the original user action.
    *
    * @details Apply the local assignments while retaining the whole-tool defaults.
    *
    * @param None.
    *
    * @return None.
    */
   //------------------------------------------------------------------------------
   void redo() override
   {
      apply(true);
   }
};

//------------------------------------------------------------------------------
/**
 * @brief Override the destination of the selected component.
 *
 * @details Translate the selected face set to persistent paint leaves before constructing the command.
 *
 * @param aTarget Destination tool ID.
 *
 * @return None.
 */
//------------------------------------------------------------------------------
void Comparison::assignPart(int aTarget)
{
   if (hasPart() && aTarget >= 1 && aTarget <= mRack.size() + mMixes.size())
   {
      PartCommand *tChange = new PartCommand(*this, aTarget);
      // Pushing even an empty command would discard a valid redo branch.
      if (tChange->empty())
      {
         delete tChange;
      }
      else
      {
         // Pushing the command performs its first redo, so the edit is applied here.
         mHistory.push(tChange);
      }
   }
}

//------------------------------------------------------------------------------
/**
 * @brief Restore whole-tool assignments for all edited components.
 *
 * @details Removing local overrides reveals the underlying whole-tool mapping.
 *
 * @param None.
 *
 * @return None.
 */
//------------------------------------------------------------------------------
void Comparison::clearParts()
{
   if (!mEdits.isEmpty())
   {
      mHistory.push(new PartCommand(*this, 0));
   }
   selectTool(0, false);
}
} // namespace ColorMapper

// UNCLASSIFIED
