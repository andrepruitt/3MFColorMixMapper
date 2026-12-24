// UNCLASSIFIED
// Copyright (c) 2026 Salt City Software
/**
 * @file ComparisonHistory.cpp
 * @brief Keep printer configuration, colors and assignments undoable.
 *
 * A rack resize can move the first virtual tool number. ConfigurationCommand captures related settings
 * together so observers never see a new rack paired with old recipe indices. PartCommand stores ranges
 * of changed leaf IDs instead of copying the mesh.
 *
 * QUndoStack calls redo() when a command is pushed. Construct the before and after values first and
 * let the command apply the edit once.
 */

#include "Comparison.hpp"
#include <algorithm>

namespace ColorMapper
{
/** Keep palette changes and any displaced assignments together in history.
 * Qt containers share the old data until an actual change is needed. */
class Comparison::ConfigurationCommand : public QUndoCommand
{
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
    * @param aState Snapshot to restore.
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
    * @param aView Comparison widget whose undo stack owns this command.
    * @param aSource New editable source colors.
    * @param aRack Physical slot colors indexed from one.
    * @param aProfiles New printer collection and active index.
    * @param aMixes Virtual recipes in output slot order.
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
    * @param aMode Policy for accepting virtual destinations.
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
    * @param aPlan Completed assignments and part overrides for redo.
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
    * @param aTool One-based physical or virtual destination.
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
    */
   //------------------------------------------------------------------------------
   void undo() override
   {
      apply(mBefore);
   }

   //------------------------------------------------------------------------------
   /**
    * @brief Apply the recorded result without rerunning the original user action.
    */
   //------------------------------------------------------------------------------
   void redo() override
   {
      apply(mAfter);
   }
};

/** Use the same initial assignments when opening a plate and resetting it. */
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

/** Restore the active plate using the current spool colors and tool count. */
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
   mHistory.push(tCommand);
   return true;
}

//------------------------------------------------------------------------------
/**
 * @brief Mask disabled spools for Auto-match while keeping absolute slot numbers.
 *
 * @param aColors Colors currently loaded in the printer.
 * @param aProfiles Active profile and per-slot participation settings.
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

/** Build the final result before changing the view. ColorMix::match reads
 * imported recipes from the project. Empty overrides discard prior edits. */
void Comparison::resetAndMatch(const Project &aProject, ColorMix::Mode aMode)
{
   const Palette tSources = openingColors(aProject);
   const ColorMix::Plan tPlan =
       ColorMix::match(aProject, tSources, matchingRack(mRack, mProfiles), {}, {}, aMode, optics());
   ConfigurationCommand *tCommand = new ConfigurationCommand(*this, tSources, mRack, mProfiles, tPlan.mMixes);
   tCommand->setMode(aMode);
   tCommand->setPlan(tPlan);
   tCommand->setText("Change mode and auto-match");
   mHistory.push(tCommand);
}

/** The button reuses the current edits instead of resetting the plate. */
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
   mHistory.push(tCommand);
}

void Comparison::changeMixes(const QJsonArray &aMixes)
{
   if (aMixes != mMixes && ColorMix::valid(aMixes, mRack.size()))
   {
      ConfigurationCommand *tCommand = new ConfigurationCommand(*this, mSource, mRack, mProfiles, aMixes);
      tCommand->setText("ColorMix recipes");
      mHistory.push(tCommand);
   }
}

void Comparison::configureProfiles(const Palette &aSource, const PrinterProfiles &aProfiles)
{
   const Palette tRack = aProfiles.mPrinters.at(aProfiles.mActive).rack();
   if (!(aProfiles == mProfiles) || aSource != mSource || tRack != mRack)
   {
      mHistory.push(new ConfigurationCommand(*this, aSource, tRack, aProfiles,
                                             ColorMix::valid(mMixes, tRack.size()) ? mMixes : QJsonArray()));
   }
}

void Comparison::configure(const Palette &aSource, const Palette &aRack)
{
   if (!aRack.isEmpty() && aRack.size() <= Project::MaxTools && (aSource != mSource || aRack != mRack))
   {
      mHistory.push(new ConfigurationCommand(*this, aSource, aRack, mProfiles,
                                             ColorMix::valid(mMixes, aRack.size()) ? mMixes : QJsonArray()));
   }
}

/** Capture the previous color, including the invalid "Set color" state.
 * A command changes only one swatch. Auto-match remains a separate action. */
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
    * @param aColor RGB color to compare.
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
      mView.mColorsDirty = true;
      mView.update();
      emit mView.swatchChanged(mTool, mPrinter, aColor);
   }

public:
   //------------------------------------------------------------------------------
   /**
    * @brief Retain both swatches so undo does not reopen the color picker.
    *
    * @param aView Comparison widget whose undo stack owns this command.
    * @param aTool Tool number in the edited palette.
    * @param aPrinter True for the physical rack, false for the source palette.
    * @param aOld Previous value.
    * @param aNew Replacement value.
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
    */
   //------------------------------------------------------------------------------
   void undo() override
   {
      apply(mBefore);
   }

   //------------------------------------------------------------------------------
   /**
    * @brief Apply the recorded result without rerunning the original user action.
    */
   //------------------------------------------------------------------------------
   void redo() override
   {
      apply(mAfter);
   }
};

void Comparison::changeColor(int aTool, bool aPrinter, const QColor &aColor)
{
   const Palette &tPalette = aPrinter ? mRack : mSource;
   const QColor tOld = tPalette.value(aTool);
   // Canceling or confirming an unchanged RGB value must preserve redo.
   if (aColor.isValid() && tPalette.contains(aTool) && (!tOld.isValid() || tOld.rgb() != aColor.rgb()))
   {
      mHistory.push(new ColorCommand(*this, aTool, aPrinter, tOld, QColor::fromRgb(aColor.rgb())));
   }
}

/** Restore only known file colors on this plate. Start the macro lazily
 * so pressing the button on an unchanged palette preserves redo history. */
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

/** Store both mapping snapshots so
 * Auto-match is a single action and redo never recomputes color distances.
 * Local paint overrides and the current spool colors remain independent. */
class Comparison::MappingCommand : public QUndoCommand
{
   Comparison &mView;
   const Mapping mBefore;
   const Mapping mAfter;

   //------------------------------------------------------------------------------
   /**
    * @brief Restore the command's value and notify observers after the update.
    *
    * @param aMap Complete whole-tool mapping to restore.
    */
   //------------------------------------------------------------------------------
   void apply(const Mapping &aMap)
   {
      mView.mMap = aMap;
      mView.mColorsDirty = true;
      mView.update();
      emit mView.mappingChanged();
   }

public:
   //------------------------------------------------------------------------------
   /**
    * @brief Record a complete change to the source mapping.
    *
    * @param aView Comparison widget whose undo stack owns this command.
    * @param aNew Replacement source-to-destination table.
    * @param aDescription Text shown in the undo menu.
    */
   //------------------------------------------------------------------------------
   MappingCommand(Comparison &aView, const Mapping &aNew, const QString &aDescription)
       : QUndoCommand(aDescription), mView(aView), mBefore(aView.mMap), mAfter(aNew)
   {
   }

   //------------------------------------------------------------------------------
   /**
    * @brief Restore the state captured before this edit.
    */
   //------------------------------------------------------------------------------
   void undo() override
   {
      apply(mBefore);
   }

   //------------------------------------------------------------------------------
   /**
    * @brief Apply the recorded result without rerunning the original user action.
    */
   //------------------------------------------------------------------------------
   void redo() override
   {
      apply(mAfter);
   }
};

void Comparison::changeMapping(const Mapping &aNew, const QString &aDescription)
{
   // A no-op must preserve the redo branch.
   if (aNew != mMap)
   {
      mHistory.push(new MappingCommand(*this, aNew, aDescription));
   }
}

/** One user action, stored as ranges of changed paint leaves. Zero means
 * follow the current source dropdown, even if it changed after the edit. */
class Comparison::PartCommand : public QUndoCommand
{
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
    * @param aForward True for redo or false for undo.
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
    * @param aView Comparison widget whose undo stack owns this command.
    * @param aTarget New destination, or zero to remove overrides.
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
    */
   //------------------------------------------------------------------------------
   void undo() override
   {
      apply(false);
   }

   //------------------------------------------------------------------------------
   /**
    * @brief Apply the recorded result without rerunning the original user action.
    */
   //------------------------------------------------------------------------------
   void redo() override
   {
      apply(true);
   }
};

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
         mHistory.push(tChange);
      }
   }
}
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
