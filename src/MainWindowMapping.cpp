// UNCLASSIFIED
// Copyright (c) 2026 Salt City Software
//------------------------------------------------------------------------------
/**
 * @file MainWindowMapping.cpp
 * @brief Connect picks, rows and spool buttons to assignments.
 * @date 2026-12-25
 *
 * @details A highlighted tool and a pending assignment have different effects. In the mapping step,
 *    beginAssignment() remembers the source for the next destination click. chooseTool() checks for a
 *    local part selection before changing a whole-tool default. In the printer step a physical tool
 *    click opens its swatch editor.
 *
 * @param None. Inputs are documented on the individual functions.
 *
 * @return No file-level return value.
 */
//------------------------------------------------------------------------------

#include "MainWindow.hpp"

namespace ColorMapper
{
//------------------------------------------------------------------------------
/**
 * @brief Explain why a linked mesh cannot be changed independently.
 *
 * @details A leaf shared by several instances affects every occurrence of that stored mesh.
 *
 * @param None.
 *
 * @return None.
 */
//------------------------------------------------------------------------------
void MainWindow::linkedPart()
{
   QMessageBox::information(this, "Shared mesh",
                            "This mesh has linked copies. Make the copies independent in the "
                            "slicer before editing one part.");
}

//------------------------------------------------------------------------------
/**
 * @brief Clear any pending click and show the full preview after a history step.
 *
 * @details The part being restored may differ from the current selection. The command restores the
 *    corresponding controls through the comparison signals.
 *
 * @param None.
 *
 * @return None.
 */
//------------------------------------------------------------------------------
void MainWindow::undoEdit()
{
   QUndoStack &tHistory = mComparison->history();
   if (tHistory.canUndo())
   {
      const QString tAction = tHistory.undoText();
      tHistory.undo();
      clearSelection();
      mStatusLabel->setText("Undid " + tAction + ".");
   }
}

//------------------------------------------------------------------------------
/**
 * @brief Reapply the next command and clear the pending selection.
 *
 * @details Replay the saved action without repeating the original color search.
 *
 * @param None.
 *
 * @return None.
 */
//------------------------------------------------------------------------------
void MainWindow::redoEdit()
{
   QUndoStack &tHistory = mComparison->history();
   if (tHistory.canRedo())
   {
      const QString tAction = tHistory.redoText();
      tHistory.redo();
      clearSelection();
      mStatusLabel->setText("Redid " + tAction + ".");
   }
}

//------------------------------------------------------------------------------
/**
 * @brief Clear local overrides while preserving whole-tool assignments.
 *
 * @details Keep whole-tool assignments while removing local overrides.
 *
 * @param None.
 *
 * @return None.
 */
//------------------------------------------------------------------------------
void MainWindow::resetParts()
{
   mComparison->clearParts();
   mStatusLabel->setText("Part assignments cleared. All surfaces now follow the source dropdowns.");
}

//------------------------------------------------------------------------------
/**
 * @brief Arm one spool assignment from Original or a whole-tool row.
 *
 * @details Remember which source a subsequent printer click should affect.
 *
 * @param aSource Source tool ID.
 *
 * @return None.
 */
//------------------------------------------------------------------------------
void MainWindow::beginAssignment(int aSource)
{
   if (mStage == Stage::Mapping && mActiveSourceTools.contains(aSource))
   {
      mPendingSource = aSource;
      const bool tLocal = mComparison->hasPart();
      showSelection(aSource, false);
      updatePrompt();
      for (const ToolSlot &tTool : mPrinterTools)
      {
         tTool.mSlotLabel->setToolTip(
             tLocal ? QString("Assign only the highlighted part to tool %1").arg(tTool.mNumber)
                    : QString("Map all of source %1 to printer tool %2").arg(aSource).arg(tTool.mNumber));
      }
      if (tLocal && !mTools->isHidden())
      {
         mStatusLabel->setText("Only the highlighted region will change. Choose a printer tool or press Esc.");
      }
      else if (mTools->isHidden())
      {
         mStatusLabel->setText(
             QString("Source %1 selected. Use the expand button again to show the spools.").arg(aSource));
      }
      else
      {
         mStatusLabel->setText(QString("Source %1 selected. Choose a spool "
                                       "to map all its surfaces, or press Esc to cancel.")
                                   .arg(aSource));
      }
   }
}

//------------------------------------------------------------------------------
/**
 * @brief Disarm the pending source click.
 *
 * @details Clear the pending source without editing any existing assignments.
 *
 * @param None.
 *
 * @return None.
 */
//------------------------------------------------------------------------------
void MainWindow::cancelAssignment()
{
   if (mPendingSource)
   {
      mPendingSource = 0;
      updatePrompt();
      for (const ToolSlot &tTool : mPrinterTools)
      {
         tTool.mSlotLabel->setToolTip("Highlight all sources using this printer tool");
      }
      mStatusLabel->setText("Click a surface in Original to map its source tool.");
   }
}

//------------------------------------------------------------------------------
/**
 * @brief Synchronize tool selection after a model click.
 *
 * @details Interpret the picked number in the palette belonging to the selected pane.
 *
 * @param aNumber One-based tool number.
 * @param aPrinter True for the printer side.
 *
 * @return None.
 */
//------------------------------------------------------------------------------
void MainWindow::selectionPicked(int aNumber, bool aPrinter)
{
   cancelAssignment();
   showSelection(aNumber, aPrinter);
}

//------------------------------------------------------------------------------
/**
 * @brief Interpret a tool button press using the current assignment scope.
 *
 * @details The current workflow step distinguishes color editing from mapping. Local scope
 *    additionally requires a selected part.
 *
 * @param None.
 *
 * @return None.
 */
//------------------------------------------------------------------------------
void MainWindow::chooseTool()
{
   int tNumber = sender()->property("number").toInt();
   bool tPrinter = sender()->property("printer").toBool();
   if (tPrinter && mStage == Stage::Printer && tNumber >= 1 && tNumber <= mToolCount)
   {
      mPrinterTools.at(tNumber - 1).mSlotLabel->setChecked(false);
      editSwatch(tNumber - 1, true);
      return;
   }
   if (tPrinter && mPendingSource)
   {
      const int tSource = mPendingSource;
      cancelAssignment();
      if (mComparison->hasPart())
      {
         mComparison->assignPart(tNumber);
         showSelection(tSource, false);
         mStatusLabel->setText(
             QString("Highlighted part assigned to T%1. Source dropdowns remain the defaults.").arg(tNumber));
         return;
      }
      // Explicit part edits take priority over the source defaults.
      mapSource(tSource, tNumber);
      mComparison->selectTool(tNumber, true);
      mStatusLabel->setText(QString("Source %1 mapped to printer tool %2. Click another surface "
                                    "in Original to continue.")
                                .arg(tSource)
                                .arg(tNumber));
   }
   else if (mComparison->selectedTool() == tNumber && mComparison->printerSelection() == tPrinter)
   {
      clearSelection();
   }
   else
   {
      mComparison->selectTool(tNumber, tPrinter);
      if (!tPrinter && !mPartOnly->isChecked())
      {
         beginAssignment(tNumber);
      }
   }
}

//------------------------------------------------------------------------------
/**
 * @brief Remove highlighting from the list and both previews.
 *
 * @details Clear both the visible highlight and any pending assignment.
 *
 * @param None.
 *
 * @return None.
 */
//------------------------------------------------------------------------------
void MainWindow::clearSelection()
{
   if (mBusy)
   {
      cancelOperation();
   }
   else
   {
      mComparison->selectTool(0, false);
   }
}

//------------------------------------------------------------------------------
/**
 * @brief Link both sides without changing the keyboard selection.
 *
 * @details Emphasize the selected button without changing the color it represents.
 *
 * @param aButton Button to highlight.
 * @param aSelected Current selection.
 * @param aLinked Whether the tool is linked to the selection.
 *
 * @return None.
 */
//------------------------------------------------------------------------------
void MainWindow::markButton(QPushButton *aButton, bool aSelected, bool aLinked)
{
   aButton->setChecked(aSelected);
   if (aButton->property("printer").toBool())
   {
      aButton->setProperty("linked", aLinked);
      aButton->update();
   }
   else
   {
      QWidget *tFrame = aButton->parentWidget();
      const QString tStyle =
          aSelected || aLinked ? "#card {border:2px solid #ff7915; border-radius:8px; background:#412815;}" : QString();
      if (tFrame->styleSheet() != tStyle)
      {
         tFrame->setStyleSheet(tStyle);
      }
   }
}

//------------------------------------------------------------------------------
/**
 * @brief Reveal the selected tool and its linked row.
 *
 * @details Reveal the relevant row even when the user selected a face outside the panel.
 *
 * @param aNumber One-based tool ID, or zero to clear the selection.
 * @param aPrinter True for the printer side, false for the source side.
 *
 * @return None.
 */
//------------------------------------------------------------------------------
void MainWindow::scrollToSelection(int aNumber, bool aPrinter)
{
   if (aNumber && mTools->isVisible())
   {
      if (aPrinter && aNumber <= mToolCount)
      {
         mRackScroll->ensureWidgetVisible(mPrinterTools.at(aNumber - 1).mSlotLabel, 4, 6);
      }
      else if (!aPrinter && mSourceRows.contains(aNumber))
      {
         const int tTarget = mComparison->hasPart() ? mComparison->partTarget() : mComparison->mapping().value(aNumber);
         if (tTarget > 0 && tTarget <= mToolCount)
         {
            mRackScroll->ensureWidgetVisible(mPrinterTools.at(tTarget - 1).mSlotLabel, 4, 6);
         }
         mSourceScroll->ensureWidgetVisible(mSourceTools.at(mSourceRows.value(aNumber)).mSlotLabel->parentWidget(), 4,
                                            6);
      }
   }
}

//------------------------------------------------------------------------------
/**
 * @brief Mark the chosen row and its linked printer slots.
 *
 * @details A single source can highlight multiple destinations after part edits.
 *
 * @param aNumber One-based tool number.
 * @param aPrinter True for the printer side.
 *
 * @return None.
 */
//------------------------------------------------------------------------------
void MainWindow::showSelection(int aNumber, bool aPrinter)
{
   const Mapping &tMap = mComparison->mapping();
   updatePrompt();
   int tAssigned = tMap.size() - tMap.values().count(0);
   mCount->setText(tMap.isEmpty() ? QString()
                                  : QString("<b>%1%2 of %3 mapped</b>")
                                        .arg(tAssigned == tMap.size() ? "<font color='#65d24b'>●</font> &nbsp;" : "")
                                        .arg(tAssigned)
                                        .arg(tMap.size()));
   mClear->setEnabled(aNumber != 0);
   refreshReview();
   QSet<int> tDestinations;
   if (aNumber && !aPrinter)
   {
      tDestinations = mComparison->hasPart() ? QSet<int>{mComparison->partTarget()} : mComparison->targetsFor(aNumber);
   }
   for (const ToolSlot &tSource : mSourceTools)
   {
      bool tLinked = aPrinter && mComparison->targetsFor(tSource.mNumber).contains(aNumber);
      markButton(tSource.mSlotLabel, !aPrinter && tSource.mNumber == aNumber, tLinked);
   }
   // Apply the same selection to the physical rack and the source rows.
   for (const ToolSlot &tPrinter : mPrinterTools)
   {
      markButton(tPrinter.mSlotLabel, aPrinter && tPrinter.mNumber == aNumber,
                 tDestinations.contains(tPrinter.mNumber));
   }
   for (QPushButton *tButton : mMixButtons)
   {
      const int tId = tButton->property("number").toInt();
      const bool tActive = (aPrinter && tId == aNumber) || tDestinations.contains(tId);
      tButton->setChecked(tActive);
      if (tActive)
      {
         mMixStrip->ensureWidgetVisible(tButton, 4, 0);
      }
   }
   // Reveal the linked row after updating both sets of highlights.
   scrollToSelection(aNumber, aPrinter);
}

//------------------------------------------------------------------------------
/**
 * @brief Toggle the tool panel while retaining splitter sizes.
 *
 * @details Keep the normal splitter state available when returning from enlarged mode.
 *
 * @param aExpanded Whether to hide the side panel.
 *
 * @return None.
 */
//------------------------------------------------------------------------------
void MainWindow::expandPreview(bool aExpanded)
{
   if (aExpanded)
   {
      mNormalSizes = mSplitter->sizes();
   }
   mTools->setHidden(aExpanded);
   if (!aExpanded && !mNormalSizes.isEmpty())
   {
      mSplitter->setSizes(mNormalSizes);
   }
   if (mPendingSource)
   {
      beginAssignment(mPendingSource);
   }
   mExpand->setToolTip(aExpanded ? "Show tools" : "Enlarge preview");
}

//------------------------------------------------------------------------------
/**
 * @brief Restore all controls without recording a second command for each row.
 *
 * @details Block change notifications while mirroring assignments from history.
 *
 * @param None.
 *
 * @return None.
 */
//------------------------------------------------------------------------------
void MainWindow::syncDropdowns()
{
   const Mapping &tMap = mComparison->mapping();
   for (int tI : mActiveSourceTools)
   {
      QComboBox *tCombo = mSourceTools.at(mSourceRows.value(tI)).mTargetCombo;
      // This refresh can be triggered by undo. Suppress the change signal so
      // replaying a command does not create a new command and discard redo.
      QSignalBlocker tBlock(tCombo);
      tCombo->setCurrentIndex(tMap.value(tI) - 1);
   }
   showSelection(mComparison->selectedTool(), mComparison->printerSelection());
}

//------------------------------------------------------------------------------
/**
 * @brief Whole-tool clicks and dropdowns share the same history path.
 *
 * @details The comparison still holds the old value when currentIndexChanged fires. The source
 *    identity survives row reordering and palette changes.
 *
 * @param aSource Source tool ID.
 * @param aTarget Destination tool ID.
 *
 * @return None.
 */
//------------------------------------------------------------------------------
void MainWindow::mapSource(int aSource, int aTarget)
{
   if (mActiveSourceTools.contains(aSource) && aTarget >= 1 && aTarget <= mToolCount + mComparison->mixes().size())
   {
      Mapping tNext = mComparison->mapping();
      tNext[aSource] = aTarget;
      mComparison->changeMapping(tNext, QString("assignment of source %1 to T%2").arg(aSource).arg(aTarget));
   }
}

//------------------------------------------------------------------------------
/**
 * @brief Apply a dropdown destination to its source.
 *
 * @details Resolve the selected destination from item data rather than the label text.
 *
 * @param aIndex Zero-based selection index.
 *
 * @return None.
 */
//------------------------------------------------------------------------------
void MainWindow::selectionChanged(int aIndex)
{
   cancelAssignment();
   mapSource(sender()->property("sourceNumber").toInt(), aIndex + 1);
   mStatusLabel->setText("Preview updated. Review the mapped colors before saving.");
}

//------------------------------------------------------------------------------
/**
 * @brief Initialize a project or refresh swatches without adding a history entry.
 *
 * @details Geometry can remain cached when only mapping and emphasis change.
 *
 * @param None.
 *
 * @return None.
 */
//------------------------------------------------------------------------------
void MainWindow::updatePreview()
{
   Palette tSource;
   Mapping tMap;
   for (int tI : mActiveSourceTools)
   {
      tSource[tI] = mSourceTools.at(mSourceRows.value(tI)).mColor;
      tMap[tI] = mSourceTools.at(mSourceRows.value(tI)).mTargetCombo->currentIndex() + 1;
   }
   mComparison->setColors(tSource, rack(), tMap);
   showSelection(mComparison->selectedTool(), mComparison->printerSelection());
}

//------------------------------------------------------------------------------
/**
 * @brief Read the active physical slots in printer order.
 *
 * @details Read the active physical palette before adding any virtual destinations.
 *
 * @param None.
 *
 * @return Physical filament colors keyed by one-based slot number.
 */
//------------------------------------------------------------------------------
Palette MainWindow::rack() const
{
   Palette tRack;
   for (int tI = 0; tI < mToolCount; ++tI)
   {
      tRack[tI + 1] = mPrinterTools.at(tI).mColor;
   }
   return tRack;
}
} // namespace ColorMapper

// UNCLASSIFIED
