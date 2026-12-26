// UNCLASSIFIED
// Copyright (c) 2026 Salt City Software
/** @file MainWindowPrinter.cpp */

#include "MainWindow.hpp"

namespace ColorMapper
{
void MainWindow::updatePrompt()
{
   QString tText =
       mPartOnly->isChecked() ? "Pick a part in Original" : "Pick a color on the model, then choose a spool.";
   if (mPendingSource)
   {
      const QColor tColor = mComparison->sourceColors().value(mPendingSource);
      tText = QString("<font color='%1'>●</font> &nbsp;%2")
                  .arg(tColor.isValid() ? tColor.name() : "#aaa",
                       mComparison->hasPart() ? QString("Choose a spool for this part")
                                              : QString("Choose a spool for %1").arg(Studio::colorName(tColor)));
   }
   else if (mComparison->printerSelection())
   {
      tText = QString("Showing sources assigned to T%1").arg(mComparison->selectedTool());
   }
   mPrinterGroup->setText(tText);
}

//------------------------------------------------------------------------------
/**
 * @brief List the material name and all uses of a source tool.
 *
 * @param aProject Imported file before mapping.
 * @param aId Source tool number.
 * @return Text for the file colors table.
 */
//------------------------------------------------------------------------------
static QString sourceUsage(const Project &aProject, int aId)
{
   QStringList tWhere;
   if (aProject.mMaterialNames.contains(aId))
   {
      tWhere << aProject.mMaterialNames.value(aId);
   }
   if (aProject.mObjectTools.contains(aId))
   {
      tWhere << "Object";
   }
   if (aProject.mVolumeTools.contains(aId))
   {
      tWhere << "Part";
   }
   if (aProject.mPaintTools.contains(aId))
   {
      tWhere << "Paint";
   }
   if (aProject.mFeatureTools.contains(aId))
   {
      tWhere << "Settings";
   }
   if (aProject.mMixInputs.contains(aId))
   {
      tWhere << "ColorMix";
   }
   return tWhere.isEmpty() ? QString("Unused") : tWhere.join(", ");
}

void MainWindow::showFileColors()
{
   QDialog tDialog(this);
   tDialog.setWindowTitle(mProject.mFormatName + " file colors");
   tDialog.setStyleSheet(R"(
      QDialog, QLabel { background:#16171a; color:#eff0f2; }
      QTableWidget { background:#202125; alternate-background-color:#28292d; color:white;
                     border:1px solid #45464a; selection-background-color:#783d19; }
      QHeaderView::section { background:#343539; color:white; border:none; padding:8px; }
      QPushButton { color:white; background:#cc5100; border-radius:6px; padding:7px 20px; }
    )");
   QVBoxLayout tLayout(&tDialog);
   QLabel tHint("Original uses the extruder color when available, then the filament color. "
                "Unused slots are shown here only. Virtual tools use ColorMix recipes.");
   if (mProject.mFormat == Project::Wavefront)
   {
      tHint.setText(mProject.mImportNote);
   }
   else if (mProject.isStudio())
   {
      tHint.setText(
          "Original uses the filament color first, then the extruder color. Only the selected plate is mapped.");
   }
   else if (mProject.mFormat == Project::Standard)
   {
      tHint.setText("Material and color group entries become source tools. Different vertex colors are approximated "
                    "with four painted regions per triangle.");
   }
   else if (mProject.mFormat == Project::Cura)
   {
      tHint.setText("Cura extruder 0 is T1. Colors from local profiles may be missing. Click a source swatch to enter "
                    "a missing color.");
   }
   if (!mProject.mSuggestedColors.isEmpty())
   {
      tHint.setText(tHint.text() + " A dash means no file color. Suggested swatches are editable placeholders.");
   }
   tHint.setWordWrap(true);
   tLayout.addWidget(&tHint);
   QSet<int> tIds = mProject.mUsed;
   for (int tId : mProject.mColors.keys())
   {
      tIds.insert(tId);
   }
   QList<int> tSorted = tIds.values();
   std::sort(tSorted.begin(), tSorted.end());
   QTableWidget tTable(tSorted.size(), 5);
   tTable.setHorizontalHeaderLabels({"Tool", "Original", "Extruder", "Filament", "Referenced by"});
   if (mProject.mFormat == Project::Standard || mProject.mFormat == Project::Cura ||
       mProject.mFormat == Project::Wavefront)
   {
      tTable.hideColumn(2);
      tTable.hideColumn(3);
   }
   tTable.setEditTriggers(QAbstractItemView::NoEditTriggers);
   tTable.setSelectionBehavior(QAbstractItemView::SelectRows);
   tTable.setAlternatingRowColors(true);
   tTable.setShowGrid(false);
   tTable.verticalHeader()->hide();
   tTable.verticalHeader()->setDefaultSectionSize(36);
   tTable.horizontalHeader()->setStretchLastSection(true);
   tTable.setIconSize(QSize(22, 22));
   for (int tI = 0; tI < tSorted.size(); ++tI)
   {
      const int tId = tSorted.at(tI);
      const int tMix = ColorMix::indexOf(mProject.mMixes, tId);
      const QString tLabel = tMix < 0 ? QString("T%1").arg(tId) : QString("V%1 (T%2)").arg(tMix + 1).arg(tId);
      tTable.setItem(tI, 0, new QTableWidgetItem(tLabel));
      int tColumn = 1;
      for (const QColor &tColor :
           {mProject.mColors.value(tId), mProject.mExtruderColors.value(tId), mProject.mFilamentColors.value(tId)})
      {
         QTableWidgetItem *tCell = new QTableWidgetItem("—");
         if (tColor.isValid())
         {
            tCell->setIcon(Studio::sphere(tColor));
            tCell->setText(tColor.name().toUpper());
         }
         if (tMix >= 0)
         {
            tCell->setToolTip(originalMixTip(tId));
         }
         tTable.setItem(tI, tColumn++, tCell);
      }
      const QString tText = sourceUsage(mProject, tId);
      QTableWidgetItem *tUsage = new QTableWidgetItem(tText);
      tUsage->setToolTip(tText);
      tTable.setItem(tI, 4, tUsage);
   }
   tTable.resizeColumnsToContents();
   tTable.setColumnWidth(0, qMax(70, tTable.columnWidth(0) + 12));
   for (int tI = 1; tI <= 3; ++tI)
   {
      tTable.setColumnWidth(tI, qMax(125, tTable.columnWidth(tI)));
   }
   tLayout.addWidget(&tTable);
   QDialogButtonBox tButtons(QDialogButtonBox::Close);
   connect(&tButtons, &QDialogButtonBox::rejected, &tDialog, &QDialog::reject);
   tLayout.addWidget(&tButtons);
   tDialog.resize(790, qBound(260, 180 + 36 * tTable.rowCount(), 580));
   tDialog.exec();
}

void MainWindow::restoreAuthorColors()
{
   cancelAssignment();
   const int tChanged = mComparison->restoreAuthorColors(mProject.mColors);
   QString tMessage = tChanged ? QString("Restored author colors. Printer tools and assignments are unchanged.")
                               : QString("Already using all available author colors.");
   const int tMissing = mActiveSourceTools.size() - mKnownColors;
   if (tMissing)
   {
      tMessage += QString(" Kept %1 without a file color.").arg(tMissing);
   }
   mStatusLabel->setText(tMessage);
}

void MainWindow::editMixes()
{
   MixDialog tDialog(this, rack(), mComparison->mixes(), mComparison->optics(), mProject.mOptics.mHeight);
   if (tDialog.exec() == QDialog::Accepted)
   {
      if (tDialog.recipes().size() < mComparison->mixes().size() &&
          QMessageBox::question(
              this, "Remove virtual extruders?",
              "Mappings to removed recipes will be cleared. Affected parts will follow their source. Continue?") !=
              QMessageBox::Yes)
      {
         return;
      }
      cancelAssignment();
      mComparison->changeMixes(tDialog.recipes());
   }
}

QString MainWindow::originalMixTip(int aTool) const
{
   const int tIndex = ColorMix::indexOf(mProject.mMixes, aTool);
   if (tIndex < 0)
   {
      return QString();
   }
   return Studio::mixTip(mProject.mMixes.at(tIndex).toObject(), mProject.mColors, tIndex + 1, aTool,
                         mProject.mColors.value(aTool), true);
}

void MainWindow::refreshMixButtons(const Palette &aColors)
{
   mMixButton->setEnabled(!mProject.mPath.isEmpty() && mToolCount >= 2);
   mMixButton->setText(mComparison->mixes().isEmpty() ? "+ ColorMix" : "Edit ColorMix");
   mMixButtons.clear();
   QWidget *tRow = new QWidget;
   QHBoxLayout *tLayout = new QHBoxLayout(tRow);
   tRow->setObjectName("strip");
   tLayout->setContentsMargins(0, 0, 0, 0);
   tLayout->setSizeConstraint(QLayout::SetMinimumSize);
   tLayout->addWidget(new QLabel("Virtual"));
   for (int tI = mToolCount + 1; tI <= aColors.size(); ++tI)
   {
      QPushButton *tButton =
          new QPushButton(Studio::sphere(aColors.value(tI)),
                          QString("V%1  %2").arg(tI - mToolCount).arg(Studio::colorName(aColors.value(tI))));
      tButton->setIconSize(QSize(26, 26));
      tButton->setCheckable(true);
      tButton->setProperty("number", tI);
      tButton->setProperty("printer", true);
      tButton->setToolTip(Studio::mixTip(mComparison->mixes().at(tI - mToolCount - 1).toObject(), aColors,
                                         tI - mToolCount, tI, aColors.value(tI)));
      tButton->setAccessibleDescription(tButton->toolTip());
      connect(tButton, &QPushButton::clicked, this, &MainWindow::chooseTool);
      tLayout->addWidget(tButton);
      mMixButtons.append(tButton);
   }
   tLayout->addStretch();
   mMixStrip->setWidget(tRow);
   tRow->setAutoFillBackground(false);
   mMixStrip->setVisible(mStage == Stage::Mapping && !mMixButtons.isEmpty());
}

QString MainWindow::originalPrinter() const
{
   if (mProject.mPath.isEmpty())
   {
      return "Use the printer from each 3MF";
   }
   if (!mProject.mPrinterId.isEmpty())
   {
      return mProject.mPrinterId;
   }
   return mProject.mPrinterModel.isEmpty() ? "Unspecified"
                                           : (mProject.mPrinterModel + " " + mProject.mPrinterVariant).trimmed();
}

QString MainWindow::displayedPreset() const
{
   const QString tTarget = mComparison->profiles().outputTarget();
   return tTarget.isEmpty() ? PrinterTarget::originalPreset(mProject) : tTarget;
}

void MainWindow::refreshPrinterTarget()
{
   const QString tName = mComparison->profiles().outputTarget();
   mTarget->setPrinter(true, tName.isEmpty() ? originalPrinter() : tName, displayedPreset(), tName.isEmpty());
}

void MainWindow::chooseTarget()
{
   PrinterProfiles tProfiles = mComparison->profiles();
   const QString tPreset = displayedPreset();
   // A model match can identify the photo without identifying the nozzle.
   const bool tUnknownVariant = tProfiles.outputTarget().isEmpty() && !tPreset.isEmpty() &&
                                tPreset.compare(mProject.mPrinterId.trimmed(), Qt::CaseInsensitive) != 0 &&
                                PrinterTarget::settings(tPreset)
                                        .value("printer_variant")
                                        .toString()
                                        .compare(mProject.mPrinterVariant, Qt::CaseInsensitive) != 0;
   TargetPicker tPicker(this, originalPrinter(), tPreset, tUnknownVariant);
   if (tPicker.exec() != QDialog::Accepted || tPicker.selection() == tProfiles.outputTarget())
   {
      return;
   }
   const QString tSelected = tPicker.selection();
   const int tCount = PrinterTarget::count(tSelected);
   if (tCount && tCount != mToolCount)
   {
      QString tMessage = QString("This target uses %1 physical slots. Create a separate rack using "
                                 "your current colors? Your existing printer profile will be retained.")
                             .arg(tCount);
      if (tCount < mToolCount)
      {
         tMessage += "\n\nAssignments to unavailable slots will be cleared. Incompatible ColorMix "
                     "recipes and their assignments will also be removed.";
      }
      if (QMessageBox::question(this, "Change printer tool count", tMessage, QMessageBox::Yes | QMessageBox::Cancel,
                                QMessageBox::Cancel) != QMessageBox::Yes)
      {
         return;
      }
      PrinterProfile tRack = tProfiles.mPrinters.at(tProfiles.mActive);
      tRack.mCount = tCount;
      tRack.mPreset = "custom";
      const QString tBase = tSelected.left(54);
      tRack.mName = tBase;
      for (int tI = 2; tProfiles.contains(tRack.mName); ++tI)
      {
         tRack.mName = tBase + QString(" (%1)").arg(tI);
      }
      tProfiles.mActive = tProfiles.mPrinters.size();
      tProfiles.mPrinters.append(tRack);
   }
   tProfiles.mPrinters[tProfiles.mActive].mTargetId = tSelected;
   mComparison->configureProfiles(mComparison->sourceColors(), tProfiles);
}

void MainWindow::editSetup()
{
   ColorSetup tDialog(this, mComparison->sourceColors(), mProject.mColors, mComparison->profiles(),
                      mComparison->mapping(), mComparison->edits());
   if (tDialog.exec() == QDialog::Accepted)
   {
      PrinterProfiles tProfiles = tDialog.profiles();
      // Colors & tools can edit several profiles before Apply.
      QStringList tIncompatible;
      for (PrinterProfile &tProfile : tProfiles.mPrinters)
      {
         if (!tProfile.mTargetId.isEmpty() && PrinterTarget::count(tProfile.mTargetId) != tProfile.mCount)
         {
            tIncompatible.append(tProfile.mName);
            tProfile.mTargetId.clear();
         }
      }
      if (!tIncompatible.isEmpty() &&
          QMessageBox::question(this, "Reset incompatible printer targets",
                                "The new tool counts no longer match the saved printers. Reset these profiles "
                                "to Keep original?\n\n" +
                                    tIncompatible.join("\n"),
                                QMessageBox::Yes | QMessageBox::Cancel, QMessageBox::Cancel) != QMessageBox::Yes)
      {
         return;
      }
      if (!ColorMix::valid(mComparison->mixes(), tProfiles.mPrinters.at(tProfiles.mActive).mCount) &&
          QMessageBox::question(
              this, "Unavailable ColorMix tools",
              "This profile cannot use all recipe components. Clear the recipes and their assignments?") !=
              QMessageBox::Yes)
      {
         return;
      }
      mComparison->configureProfiles(tDialog.sources(), tProfiles);
   }
}

void MainWindow::changeOptics()
{
   mComparison->setOptics(mProject.mOptics, mOpticalMode->isChecked());
   refreshTargetDropdowns(false);
   refreshReview();
   mStatusLabel->setText(mOpticalMode->isChecked() ? "Optical estimates enabled. Run Auto-match to revise recipes."
                                                   : "Prusa estimates enabled. Run Auto-match to revise recipes.");
}

void MainWindow::syncMatchMode()
{
   const QSignalBlocker tBlock(mMatchMode);
   mMatchMode->setCurrentIndex(mMatchMode->findData(int(mComparison->matchMode())));
}

void MainWindow::syncSetup()
{
   syncMatchMode();
   const Palette &tActive = mComparison->printerColors();
   mToolCount = tActive.size();
   const PrinterProfiles &tProfiles = mComparison->profiles();
   const Palette &tColors = tProfiles.mPrinters.at(tProfiles.mActive).mColors;
   syncProfileList();
   refreshPrinterTarget();
   updatePrompt();
   for (ToolSlot &tTool : mPrinterTools)
   {
      bool tEnabled = tTool.mNumber <= mToolCount;
      tTool.mSlotLabel->parentWidget()->setVisible(tEnabled);
      if (tTool.mColor != tColors.value(tTool.mNumber))
      {
         tTool.mColor = tColors.value(tTool.mNumber);
         updateButtonAppearance(tTool, true);
      }
   }
   for (ToolSlot &tSource : mSourceTools)
   {
      tSource.mColor = mComparison->sourceColors().value(tSource.mNumber);
      updateButtonAppearance(tSource, false);
   }
   savePrinterRack();
   refreshTargetDropdowns();
   refreshReview();
   mStatusLabel->setText(mComparison->mapping().values().contains(0)
                             ? "Choose new destinations for unassigned sources or use Auto-match."
                             : "Colors and tools updated. Use Auto-match to recalculate assignments.");
}

bool MainWindow::eventFilter(QObject *aObject, QEvent *aEvent)
{
   if ((aObject == mProfile || aObject == mWipeTower) && aEvent->type() == QEvent::Wheel &&
       !static_cast<QComboBox *>(aObject)->hasFocus())
   {
      aEvent->ignore();
      return true;
   }
   if (aObject == mComparison && aEvent->type() == QEvent::ToolTip)
   {
      QHelpEvent *tHelp = static_cast<QHelpEvent *>(aEvent);
      const int tMapped = mComparison->visibleFace(tHelp->pos(), true);
      QString tTip;
      if (tMapped >= 0)
      {
         const int tIndex = mComparison->destination(tMapped) - mToolCount - 1;
         if (tIndex >= 0 && tIndex < mMixButtons.size())
         {
            tTip = mMixButtons.at(tIndex)->toolTip();
         }
      }
      else
      {
         const int tSource = mComparison->visibleFace(tHelp->pos(), false);
         if (tSource >= 0 && tSource < mProject.mScene.mFaces.size())
         {
            tTip = originalMixTip(mProject.mScene.mFaces.at(tSource).mTool);
         }
      }
      if (!tTip.isEmpty())
      {
         QToolTip::showText(tHelp->globalPos(), tTip, mComparison);
         return true;
      }
   }
   if (aObject == mComparison && aEvent->type() == QEvent::Resize)
   {
      mLink->move(mComparison->width() / 2 - 20, mComparison->height() / 2 - 20);
      mNav->adjustSize();
      mNav->move((mComparison->width() - mNav->width()) / 2, mComparison->height() - mNav->height() - 9);
   }
   return QWidget::eventFilter(aObject, aEvent);
}
} // namespace ColorMapper

// UNCLASSIFIED
