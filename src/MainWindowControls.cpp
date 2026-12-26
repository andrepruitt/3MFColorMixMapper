// UNCLASSIFIED
// Copyright (c) 2026 Salt City Software
//------------------------------------------------------------------------------
/**
 * @file MainWindowControls.cpp
 * @brief Build and synchronize source and destination controls.
 * @date 2026-12-25
 *
 * @details A programmatic refresh must reflect the current assignments without turning the refresh
 *    into another user edit.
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
 * @brief Synchronize the tool icon, label and color description.
 *
 * @details The swatch and the selection indicator describe independent properties of the row.
 *
 * @param aSlot Tool row to update.
 * @param aPrinter True for the printer side.
 *
 * @return None.
 */
//------------------------------------------------------------------------------
void MainWindow::updateButtonAppearance(ToolSlot &aSlot, bool aPrinter)
{
   QString tHex = aSlot.mColor.isValid() ? aSlot.mColor.name().toUpper() : "Set color";
   aSlot.mColorBtn->setToolTip(QString("Edit tool %1 color (%2)").arg(aSlot.mNumber).arg(tHex));
   aSlot.mColorBtn->setAccessibleName(aSlot.mColorBtn->toolTip());
   const bool tSuggested =
       !aPrinter && aSlot.mColor.isValid() && mProject.mSuggestedColors.value(aSlot.mNumber) == aSlot.mColor;
   const QString tName = tSuggested ? QString("Suggested") : Studio::colorName(aSlot.mColor);
   aSlot.mSlotLabel->setText(aPrinter ? QString("T%1  %2").arg(aSlot.mNumber).arg(tName) : tName);
   aSlot.mSlotLabel->setAccessibleName(
       QString(aPrinter ? "Printer T%1 %2" : "Source %1 %2").arg(aSlot.mNumber).arg(tName));
   if (aPrinter)
   {
      aSlot.mSlotLabel->setIcon(Studio::spool(aSlot.mColor));
   }
   else
   {
      QPushButton *tSwatch = static_cast<Studio::SourceButton *>(aSlot.mSlotLabel)->swatch();
      tSwatch->setIcon(Studio::sphere(aSlot.mColor));
      tSwatch->setToolTip(tSuggested ? QString("No recorded color for tool %1. Click to replace the suggested %2.")
                                           .arg(aSlot.mNumber)
                                           .arg(tHex)
                                     : QString("Edit source %1 color (%2)").arg(aSlot.mNumber).arg(tHex));
      const QString tRecipe = originalMixTip(aSlot.mNumber);
      if (!tRecipe.isEmpty())
      {
         tSwatch->setToolTip(tRecipe + "\n" + tSwatch->toolTip());
         aSlot.mColorBtn->setToolTip(tSwatch->toolTip());
      }
      tSwatch->setAccessibleName(tSwatch->toolTip());
   }
}

//------------------------------------------------------------------------------
/**
 * @brief Build rows only for referenced tools.
 *
 * @details A separate scrollbar keeps the printer buttons available while scrolling a long list of
 *    sources. Preserve source IDs even if the original file skipped some tool numbers.
 *
 * @param aUsedToolNumbers Referenced source IDs.
 *
 * @return None.
 */
//------------------------------------------------------------------------------
void MainWindow::setVisibleSourceTools(const QSet<int> &aUsedToolNumbers)
{
   mActiveSourceTools = aUsedToolNumbers;
   mKnownColors = 0;
   for (int tId : aUsedToolNumbers)
   {
      if (mProject.mColors.value(tId).isValid())
      {
         ++mKnownColors;
      }
   }
   mFileColors->setVisible(!mProject.mPath.isEmpty());
   mAuthorColors->setEnabled(mKnownColors > 0);
   mAuthorColors->setToolTip(aUsedToolNumbers.isEmpty() ? QString("Open a model first.")
                             : !mKnownColors
                                 ? QString("No source colors were found in this file.")
                                 : QString("Restore %1 of %2 source colors from this file. Keep any colors missing "
                                           "from the file. Printer colors and assignments stay unchanged.")
                                       .arg(mKnownColors)
                                       .arg(aUsedToolNumbers.size()));
   mSourceTools.clear();
   // Drop old row references before rebuilding the scroll contents.
   mSourceRows.clear();
   mEmptyPlaceholderLabel->setVisible(aUsedToolNumbers.isEmpty());
   mSourceScroll->setVisible(!aUsedToolNumbers.isEmpty());
   QWidget *tRows = new QWidget;
   tRows->setObjectName("strip");
   QVBoxLayout *tMapGrid = new QVBoxLayout(tRows);
   tMapGrid->setSpacing(0);
   tMapGrid->setContentsMargins(0, 0, 0, 0);
   const Palette tPreview = mProject.previewColors();
   QList<int> tIds = aUsedToolNumbers.values();
   // Sort numeric tool IDs so gaps in the source numbering do not create blank rows.
   std::sort(tIds.begin(), tIds.end());
   for (int tI = 0; tI < tIds.size(); ++tI)
   {
      const int tId = tIds.at(tI);
      mSourceRows.insert(tId, tI);
      mSourceTools.append(ToolSlot(tId, QString(), tPreview.value(tId)));
      QPushButton *tSrcLbl = toolButton(tId, false);
      const QColor tFileColor = mProject.mColors.value(tId);
      tSrcLbl->setToolTip(
          tFileColor.isValid()
              ? QString("Author color · %1 %2").arg(Studio::colorName(tFileColor), tFileColor.name().toUpper())
              : QString("No color recorded for this source in the file."));

      const int tMix = ColorMix::indexOf(mProject.mMixes, tId);
      if (tMix >= 0)
      {
         tSrcLbl->setProperty("virtualName", QString("V%1").arg(tMix + 1));
         tSrcLbl->setToolTip(originalMixTip(tId));
      }
      QPushButton *tSrcColorBtn = editButton();
      connect(static_cast<Studio::SourceButton *>(tSrcLbl)->swatch(), &QPushButton::clicked, tSrcColorBtn,
              &QPushButton::click);
      QLabel *tArrowLbl = new QLabel("→", this);
      tArrowLbl->setAlignment(Qt::AlignCenter);

      QComboBox *tCombo = new Studio::Destination(this);
      tSrcLbl->setMinimumWidth(126);
      tSrcLbl->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Expanding);
      tCombo->setMinimumWidth(132);
      tCombo->setIconSize(QSize(30, 30));
      tCombo->setAccessibleName(QString("Printer tool for source %1").arg(tId));
      tCombo->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);

      mSourceTools[tI].mSlotLabel = tSrcLbl;
      mSourceTools[tI].mColorBtn = tSrcColorBtn;
      mSourceTools[tI].mArrowLabel = tArrowLbl;
      mSourceTools[tI].mTargetCombo = tCombo;
      tCombo->setProperty("sourceNumber", tId);
      connect(tCombo, static_cast<void (QComboBox::*)(int)>(&QComboBox::currentIndexChanged), this,
              &MainWindow::selectionChanged);

      QFrame *tCard = new QFrame;
      tCard->setObjectName("card");
      tCard->setMinimumHeight(44);
      tCard->setMaximumHeight(54);
      QHBoxLayout *tRow = new QHBoxLayout(tCard);
      tRow->setContentsMargins(7, 3, 7, 3);
      tRow->setSpacing(4);
      tRow->addWidget(tSrcLbl, 1);
      tSrcColorBtn->setParent(tCard);
      tSrcColorBtn->hide();
      tArrowLbl->setFixedWidth(32);
      tArrowLbl->setStyleSheet("font-size:22px;");
      tRow->addWidget(tArrowLbl);
      tRow->addWidget(tCombo, 1);
      tMapGrid->addWidget(tCard, 1);
      updateButtonAppearance(mSourceTools[tI], false);
      tSrcColorBtn->setProperty("row", tI);
      connect(tSrcColorBtn, &QPushButton::clicked, this, &MainWindow::editSource);
   }
   tMapGrid->setAlignment(Qt::AlignTop);
   tMapGrid->setSizeConstraint(QLayout::SetMinimumSize);
   mSourceScroll->setWidget(tRows);
   tRows->setAutoFillBackground(false);
}

//------------------------------------------------------------------------------
/**
 * @brief Persist the active printer and loaded colors.
 *
 * @details Store the complete collection so inactive printers retain their own nozzle and tower
 *    policy.
 *
 * @param None.
 *
 * @return None.
 */
//------------------------------------------------------------------------------
void MainWindow::savePrinterRack()
{
   QSettings tSettings(QSettings::defaultFormat(), QSettings::UserScope, "Salt City Software", MAPPER_APP_NAME);
   if (!mComparison->profiles().save(tSettings))
   {
      QMessageBox::warning(this, "Printer profiles", "Could not save printer profiles. Changes are in memory only.");
   }
}

//------------------------------------------------------------------------------
/**
 * @brief Rebuild available destinations for every source row.
 *
 * @details Use destination IDs from item data so a label change cannot alter a mapping.
 *
 * @param aResetToIdentity Whether to restore the initial mapping.
 *
 * @return None.
 */
//------------------------------------------------------------------------------
void MainWindow::refreshTargetDropdowns(bool aResetToIdentity)
{
   const Palette tChoices = ColorMix::destinations(rack(), mComparison->mixes(), mComparison->optics());
   refreshMixButtons(tChoices);
   Mapping tInitial;
   if (aResetToIdentity)
   {
      Palette tSources;
      for (const ToolSlot &tSource : mSourceTools)
      {
         tSources[tSource.mNumber] = tSource.mColor;
      }
      tInitial = Comparison::initialMapping(mProject, tSources, rack(), mComparison->mixes(), mComparison->optics());
   }
   // Share the painted icons and color names between all the dropdowns.
   QList<QIcon> tIcons;
   QStringList tLabels;
   for (int tI = 0; tI < mToolCount; ++tI)
   {
      const ToolSlot &tTool = mPrinterTools.at(tI);
      tIcons.append(Studio::sphere(tTool.mColor));
      tLabels.append(QString("T%1  %2").arg(tTool.mNumber).arg(Studio::colorName(tTool.mColor)));
   }
   for (int tI = mToolCount + 1; tI <= tChoices.size(); ++tI)
   {
      tIcons.append(Studio::sphere(tChoices.value(tI)));
      tLabels.append(QString("V%1  %2").arg(tI - mToolCount).arg(Studio::colorName(tChoices.value(tI))));
   }
   // Refresh each destination list from the same snapshot of the rack.
   for (int tRow = 0; tRow < mSourceTools.size(); ++tRow)
   {
      QComboBox *tCombo = mSourceTools[tRow].mTargetCombo;
      const ToolSlot &tSource = mSourceTools.at(tRow);
      const int tTarget = aResetToIdentity ? tInitial.value(tSource.mNumber) : tCombo->currentIndex() + 1;
      // Reflect the current state in the controls without recording another user edit.
      QSignalBlocker tGuard(tCombo);
      tCombo->clear();
      for (int tI = 0; tI < tChoices.size(); ++tI)
      {
         tCombo->addItem(tIcons.at(tI), tLabels.at(tI), tI < mToolCount ? mPrinterTools.at(tI).mCode : QString());
         tCombo->setItemData(
             tI, tI < mToolCount ? tChoices.value(tI + 1).name().toUpper() : mMixButtons.at(tI - mToolCount)->toolTip(),
             Qt::ToolTipRole);
      }

#if QT_VERSION >= QT_VERSION_CHECK(5, 15, 0)
      tCombo->setPlaceholderText("Choose tool");
#endif
      tCombo->setCurrentIndex(tTarget - 1);
   }
}

//------------------------------------------------------------------------------
/**
 * @brief Apply a color edit, undo or redo to the controls and persistent spool rack.
 *    refreshTargetDropdowns blocks combo signals and preserves the tool numbers.
 *
 * @details Reflect the current palette entry without writing a second history command.
 *
 * @param aTool One-based tool ID.
 * @param aPrinter True for the printer side.
 * @param aColor Filament RGB value.
 *
 * @return None.
 */
//------------------------------------------------------------------------------
void MainWindow::syncSwatch(int aTool, bool aPrinter, const QColor &aColor)
{
   ToolSlot &tSlot = aPrinter ? mPrinterTools[aTool - 1] : mSourceTools[mSourceRows.value(aTool)];
   tSlot.mColor = aColor;
   updateButtonAppearance(tSlot, aPrinter);
   if (aPrinter)
   {
      savePrinterRack();
      refreshTargetDropdowns(false);
   }
   updatePrompt();
   refreshReview();
   mStatusLabel->setText("Color updated. Current assignments are unchanged.");
}

//------------------------------------------------------------------------------
/**
 * @brief Edit one color without changing its tool ID.
 *
 * @details Use the selected palette side to identify the correct tool before opening the chooser.
 *
 * @param aIndex Zero-based selection index.
 * @param aPrinter True for the printer side.
 *
 * @return None.
 */
//------------------------------------------------------------------------------
void MainWindow::editSwatch(int aIndex, bool aPrinter)
{
   const ToolSlot &tSlot = (aPrinter ? mPrinterTools : mSourceTools).at(aIndex);
   const int tTool = tSlot.mNumber;
   const QString tTitle = aPrinter ? "Select filament color for printer tool %1" : "Set color for source tool %1";
   const QColor tColor = QColorDialog::getColor(tSlot.mColor.isValid() ? tSlot.mColor : QColor(Qt::white), this,
                                                tTitle.arg(tTool), QColorDialog::DontUseNativeDialog);
   if (tColor.isValid())
   {
      cancelAssignment();
      mComparison->changeColor(tTool, aPrinter, tColor);
   }
}

//------------------------------------------------------------------------------
/**
 * @brief Open the clicked printer slot in the color chooser.
 *
 * @details Physical tool colors belong to the current profile.
 *
 * @param None.
 *
 * @return None.
 */
//------------------------------------------------------------------------------
void MainWindow::editPrinter()
{
   editSwatch(sender()->property("row").toInt(), true);
}

//------------------------------------------------------------------------------
/**
 * @brief Open the clicked source swatch in the color chooser.
 *
 * @details A source edit changes the working palette and leaves the original available for
 *    restoration.
 *
 * @param None.
 *
 * @return None.
 */
//------------------------------------------------------------------------------
void MainWindow::editSource()
{
   editSwatch(sender()->property("row").toInt(), false);
}

//------------------------------------------------------------------------------
/**
 * @brief Keep tool selection separate from editing the adjacent swatch.
 *
 * @details The same number can identify a source and a printer tool, so the side is significant.
 *
 * @param aNumber One-based tool number.
 * @param aPrinter True for the printer side.
 *
 * @return Selectable tool control.
 */
//------------------------------------------------------------------------------
QPushButton *MainWindow::toolButton(int aNumber, bool aPrinter)
{
   QPushButton *tButton = nullptr;
   if (aPrinter)
   {
      tButton = new Studio::SpoolButton(this);
   }
   else
   {
      tButton = new Studio::SourceButton(this);
   }
   tButton->setProperty("number", aNumber);
   tButton->setProperty("printer", aPrinter);
   tButton->setCursor(Qt::PointingHandCursor);
   tButton->setToolTip(aPrinter ? "Highlight all sources using this printer tool"
                                : "Highlight this source tool in both models");
   tButton->setAccessibleName(QString(aPrinter ? "Printer T%1" : "Source %1").arg(aNumber));
   tButton->setCheckable(true);
   connect(tButton, &QPushButton::clicked, this, &MainWindow::chooseTool);
   return tButton;
}
} // namespace ColorMapper

// UNCLASSIFIED
