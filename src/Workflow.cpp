// UNCLASSIFIED
// Copyright (c) 2026 Salt City Software
//------------------------------------------------------------------------------
/**
 * @file Workflow.cpp
 * @brief Coordinate navigation and review before export.
 * @date 2026-12-25
 *
 * @details The three stages share the same mapping. Review derives its totals and missing assignments
 *    from the current editor state.
 *
 * @param None. Inputs are documented on the individual functions.
 *
 * @return No file-level return value.
 */
//------------------------------------------------------------------------------

#include "MainWindow.hpp"
#include <QHeaderView>
#include <QPainter>
#include <QScrollBar>

namespace ColorMapper
{
//------------------------------------------------------------------------------
/**
 * @brief Draw the workflow step number or a check mark for a completed step.
 *
 * @details Use the same badge geometry for the three navigation states.
 *
 * @param aNumber One-based workflow step.
 * @param aCurrent Number of the current step.
 *
 * @return High-DPI step badge.
 */
//------------------------------------------------------------------------------
static QIcon stepBadge(int aNumber, int aCurrent)
{
   QPixmap tImage(56, 56);
   tImage.setDevicePixelRatio(2);
   tImage.fill(Qt::transparent);
   QPainter tPainter(&tImage);
   tPainter.setRenderHint(QPainter::Antialiasing);
   tPainter.setPen(Qt::NoPen);
   tPainter.setBrush(QColor(aNumber <= aCurrent ? "#ff7100" : "#48494d"));
   tPainter.drawEllipse(QRectF(0, 0, 28, 28));
   tPainter.setPen(Qt::white);
   if (aNumber < aCurrent)
   {
      tPainter.setPen(QPen(Qt::white, 2.5, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
      tPainter.drawPolyline(QPolygon() << QPoint(7, 14) << QPoint(12, 19) << QPoint(21, 9));
   }
   else
   {
      QFont tFont = tPainter.font();
      tFont.setPixelSize(17);
      tFont.setBold(true);
      tPainter.setFont(tFont);
      tPainter.drawText(QRect(0, 0, 28, 28), Qt::AlignCenter, QString::number(aNumber));
   }
   tPainter.end();
   return QIcon(tImage);
}

//------------------------------------------------------------------------------
/**
 * @brief Build the stage selector and connect it to the shared document.
 *
 * @details The stage controls change the inspector without replacing the loaded project.
 *
 * @param aLayout Main window layout.
 *
 * @return None.
 */
//------------------------------------------------------------------------------
void MainWindow::buildSteps(QVBoxLayout *aLayout)
{
   QFrame *tBar = new QFrame;
   tBar->setObjectName("steps");
   QHBoxLayout *tLayout = new QHBoxLayout(tBar);
   tLayout->setContentsMargins(20, 0, 20, 0);
   tLayout->setSpacing(18);
   tLayout->addStretch(1);
   mPrinterStep = new QPushButton("Printer");
   mMappingStep = new QPushButton("Map colors");
   mReviewStep = new QPushButton("Review && save");
   for (QPushButton *tButton : {mPrinterStep, mMappingStep, mReviewStep})
   {
      if (tButton != mPrinterStep)
      {
         QFrame *tRule = new QFrame;
         tRule->setFixedHeight(1);
         tRule->setStyleSheet("background:#56585c;");
         tLayout->addWidget(tRule, 2);
      }
      tButton->setCheckable(true);
      tButton->setIconSize(QSize(28, 28));
      tButton->setCursor(Qt::PointingHandCursor);
      tButton->setMinimumHeight(54);
      connect(tButton, &QPushButton::clicked, this, &MainWindow::navigate);
      tLayout->addWidget(tButton);
   }
   tLayout->addStretch(1);
   aLayout->addWidget(tBar);
}

//------------------------------------------------------------------------------
/**
 * @brief Add the export summary and persistent action bar.
 *
 * @details Build the summary area separately from the editable source list.
 *
 * @param aPanel Inspector layout.
 *
 * @return None.
 */
//------------------------------------------------------------------------------
void MainWindow::buildReview(QVBoxLayout *aPanel)
{
   mReviewPanel = new QWidget;
   aPanel->addWidget(mReviewPanel, 1);
   QVBoxLayout *tReview = new QVBoxLayout(mReviewPanel);
   tReview->setContentsMargins(0, 10, 0, 8);
   tReview->setSpacing(12);
   QLabel *tTitle = new QLabel("Review assignments");
   tTitle->setObjectName("title");
   tReview->addWidget(tTitle);
   mSummary = new QLabel;
   mSummary->setWordWrap(true);
   mSummary->setTextFormat(Qt::PlainText);
   tReview->addWidget(mSummary);
   mAssignments = new QTableWidget(0, 2);
   mAssignments->setHorizontalHeaderLabels({"Source", "Printer tool"});
   mAssignments->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
   mAssignments->horizontalHeader()->setDefaultAlignment(Qt::AlignLeft | Qt::AlignVCenter);
   mAssignments->verticalHeader()->hide();
   mAssignments->verticalHeader()->setDefaultSectionSize(44);
   mAssignments->setEditTriggers(QAbstractItemView::NoEditTriggers);
   // Keep the review table read-only so edits still use the mapping controls.
   mAssignments->setSelectionMode(QAbstractItemView::NoSelection);
   mAssignments->setShowGrid(false);
   mAssignments->setAlternatingRowColors(true);
   mAssignments->setAccessibleName("Whole tool assignments");
   tReview->addWidget(mAssignments, 1);
   mChecks = new QLabel;
   mChecks->setTextFormat(Qt::PlainText);
   mChecks->setWordWrap(true);
   tReview->addWidget(mChecks);
   QPushButton *tBack = new QPushButton("←  Edit mapping");
   tBack->setObjectName("match");
   connect(tBack, &QPushButton::clicked, mMappingStep, &QPushButton::click);
   tReview->addWidget(tBack);

   QFrame *tFooter = new QFrame;
   tFooter->setObjectName("footer");
   QHBoxLayout *tActions = new QHBoxLayout(tFooter);
   tActions->setContentsMargins(0, 12, 0, 0);
   mCount = new QLabel;
   mCount->setObjectName("count");
   mCount->setTextFormat(Qt::RichText);
   tActions->addWidget(mCount, 1);
   mNext = new QPushButton;
   mNext->setObjectName("next");
   mNext->setCursor(Qt::PointingHandCursor);
   connect(mNext, &QPushButton::clicked, this, &MainWindow::navigate);
   tActions->addWidget(mNext);
   mProcessBtn = Studio::action(tActions, Studio::Save, "Save mapped project as a separate 3MF", "Save mapped 3MF");
   mProcessBtn->setObjectName("save");
   QShortcut *tSave = new QShortcut(QKeySequence::SaveAs, mBody);
   connect(tSave, &QShortcut::activated, this, &MainWindow::reviewProject);
   aPanel->addWidget(tFooter);
}

//------------------------------------------------------------------------------
/**
 * @brief Follow the active navigation button or the primary action.
 *
 * @details Resolve the requested step against the currently available document.
 *
 * @param None.
 *
 * @return None.
 */
//------------------------------------------------------------------------------
void MainWindow::navigate()
{
   if (sender() == mPrinterStep)
   {
      setStage(Stage::Printer);
   }
   else if (sender() == mMappingStep || (sender() == mNext && mStage == Stage::Printer))
   {
      if (mProject.mPath.isEmpty())
      {
         mOpen->click();
      }
      else
      {
         setStage(Stage::Mapping);
      }
   }
   else
   {
      reviewProject();
   }
}

//------------------------------------------------------------------------------
/**
 * @brief Change the inspector without replacing the document, camera or history.
 *
 * @details Coordinate navigation, panel visibility and the meaning of tool clicks.
 *
 * @param aStage Requested workflow stage.
 *
 * @return None.
 */
//------------------------------------------------------------------------------
void MainWindow::setStage(Stage aStage)
{
   const bool tLoaded = !mProject.mPath.isEmpty();
   mStage = tLoaded ? aStage : Stage::Printer;
   const bool tPrinter = mStage == Stage::Printer;
   const bool tMap = mStage == Stage::Mapping;
   const bool tReview = mStage == Stage::Review;
   mExpand->setChecked(false);
   cancelAssignment();
   mPrinterStep->setChecked(tPrinter);
   mMappingStep->setChecked(tMap);
   // Gate navigation on whether the active document has usable geometry.
   mMappingStep->setEnabled(tLoaded);
   mReviewStep->setChecked(tReview);
   mReviewStep->setEnabled(tLoaded);
   const int tCurrent = tPrinter ? 1 : tMap ? 2 : 3;
   mPrinterStep->setIcon(stepBadge(1, tCurrent));
   mMappingStep->setIcon(stepBadge(2, tCurrent));
   mReviewStep->setIcon(stepBadge(3, tCurrent));
   if (tPrinter || tMap)
   {
      mStatusLabel->setText(tPrinter ? "Choose a profile and check the loaded filament."
                                     : "Select a source or a surface in Original, then choose a spool.");
   }
   // The same spool button edits colors during setup and assigns tools during mapping.
   for (const ToolSlot &tTool : mPrinterTools)
   {
      tTool.mSlotLabel->setToolTip(tPrinter ? "Edit loaded filament color"
                                            : "Highlight all sources using this printer tool");
   }
   mProfilesPanel->setVisible(tPrinter);
   mMappingPanel->setVisible(tMap);
   mRackPanel->setVisible(!tReview);
   mScope->setVisible(tMap);
   mReviewPanel->setVisible(tReview);
   mNext->setVisible(!tReview);
   mNext->setText(!tLoaded ? "Open model  →" : tPrinter ? "Map colors  →" : "Review && save  →");
   mProcessBtn->setVisible(tReview);
   mMixButton->setVisible(tMap);
   mMixStrip->setVisible(tMap && !mMixButtons.isEmpty());
   mCount->setVisible(tLoaded);
   mTools->verticalScrollBar()->setValue(0);
   if (!tMap)
   {
      mComparison->selectTool(0, false);
   }
   // Refresh the summary from live assignments when entering review.
   if (tReview)
   {
      refreshReview();
   }
   updatePrompt();
}

//------------------------------------------------------------------------------
/**
 * @brief Review a complete mapping or focus the first incomplete row.
 *
 * @details A missing assignment should direct the user back to its editable row.
 *
 * @param None.
 *
 * @return None.
 */
//------------------------------------------------------------------------------
void MainWindow::reviewProject()
{
   if (mBusy || mProject.mPath.isEmpty())
   {
      return;
   }
   const Mapping &tMap = mComparison->mapping();
   for (const ToolSlot &tSource : mSourceTools)
   {
      if (!tMap.value(tSource.mNumber))
      {
         setStage(Stage::Mapping);
         mComparison->selectTool(tSource.mNumber, false);
         tSource.mTargetCombo->setFocus();
         mStatusLabel->setText(QString("Choose a destination for source %1 before saving.").arg(tSource.mNumber));
         return;
      }
   }
   if (mStage == Stage::Review && sender() != mReviewStep)
   {
      processFile();
   }
   else
   {
      setStage(Stage::Review);
      mStatusLabel->setText("Check the colors and target printer before saving a separate 3MF.");
   }
}

//------------------------------------------------------------------------------
/**
 * @brief Update the review table and export checks from the live preview state.
 *
 * @details Count unique destinations independently from the number of source entries.
 *
 * @param None.
 *
 * @return None.
 */
//------------------------------------------------------------------------------
void MainWindow::refreshReview()
{
   if (mStage != Stage::Review || mBusy)
   {
      return;
   }
   const Mapping &tMap = mComparison->mapping();
   const Palette tColors = ColorMix::destinations(rack(), mComparison->mixes(), mComparison->optics());
   const QString tName = QFileInfo(mProject.suggestedName()).fileName();
   const PrinterProfiles &tProfiles = mComparison->profiles();
   mSummary->setText(QString("%1\n%2  ·  %3 slots  ·  %4 virtual")
                         .arg(tName, tProfiles.mPrinters.at(tProfiles.mActive).mName)
                         .arg(mToolCount)
                         .arg(mComparison->mixes().size()));
   // Count each distinct destination once even when several sources share it.
   QSet<int> tUsed;
   bool tMissing = false;
   mAssignments->setRowCount(mSourceTools.size());
   for (int tRow = 0; tRow < mSourceTools.size(); ++tRow)
   {
      const ToolSlot &tSlot = mSourceTools.at(tRow);
      const int tTarget = tMap.value(tSlot.mNumber);
      const QColor tColor = tColors.value(tTarget);
      const QString tCode =
          tTarget > mToolCount ? QString("V%1").arg(tTarget - mToolCount) : QString("T%1").arg(tTarget);
      tMissing |= !tTarget;
      tUsed.insert(tTarget);
      mAssignments->setItem(
          tRow, 0,
          new QTableWidgetItem(Studio::sphere(tSlot.mColor),
                               QString("%1   %2").arg(tSlot.mNumber).arg(Studio::colorName(tSlot.mColor))));
      mAssignments->setItem(tRow, 1,
                            new QTableWidgetItem(Studio::sphere(tColor),
                                                 tTarget ? tCode + "   " + Studio::colorName(tColor) : "Unassigned"));
   }
   // Summarize conditions the user should review before exporting.
   QStringList tNotes;
   if (tMissing)
   {
      tNotes << "Complete the unassigned rows in Map colors.";
   }
   else if (tUsed.size() < mSourceTools.size())
   {
      tNotes << QString("%1 source colors share %2 destinations. Check merged colors.")
                    .arg(mSourceTools.size())
                    .arg(tUsed.size());
   }
   if (!mComparison->edits().isEmpty())
   {
      tNotes << "Part overrides take priority over the defaults above.";
   }
   if (mProject.mMultiplePlates)
   {
      tNotes << QString("Only plate %1 will be exported.").arg(mProject.mPlate);
   }
   if (mProject.needsConversion())
   {
      tNotes << "Converting to PrusaSlicer. Verify placement and print settings before slicing.";
   }
   // Native save panels cannot host application-specific export notes.
   const QString tPrinter = tProfiles.outputTarget();
   if (!tPrinter.isEmpty())
   {
      tNotes << QString("Target printer • %1. Printer changes can move the layout. "
                        "Verify placement and materials in PrusaSlicer.").arg(tPrinter);
   }
   else if (mProject.needsConversion())
   {
      tNotes << "Geometry and colors only. Replace the 0.4 mm placeholders with your printer profile.";
   }
   else
   {
      tNotes << "No printer override. Verify the machine and nozzle in your slicer.";
   }
   tNotes << "The original file will be preserved.";
   mChecks->setText(tNotes.join("\n\n"));
   mProcessBtn->setEnabled(!tMissing);
}
} // namespace ColorMapper

// UNCLASSIFIED
