// UNCLASSIFIED
// Copyright (c) 2026 Salt City Software
/**
 * @file MainWindowLoading.cpp
 * @brief Coordinate worker completion, plate selection and the first preview frame.
 *
 * Opening a multi-plate file can require two worker passes. The worker can first return an inventory for
 * plate selection. A second pass reads the selected plate. The saved digest prevents applying an old
 * inventory to a changed file.
 *
 * The GUI owns the final rendering step. finishOperation() can install a scene while the progress
 * display is still active. finishPreview() closes that interval after painting.
 */

#include "MainWindow.hpp"
#include "ObjSizeDialog.hpp"

namespace ColorMapper
{
void MainWindow::openProject(const QString &aName, bool aFromDialog)
{
   if (!mBusy && !aName.isEmpty())
   {
      mSwitchingPlate = false;
      mExpectedDigest.clear();
      mOpenedFromDialog = aFromDialog;
      startOperation(aName, false);
      mWorker.begin(aName);
   }
}

void MainWindow::chooseObjSize(QVector3D aExtent, const QString &aDeclared)
{
   if (mCanceled || !mBusy)
   {
      return;
   }
   mStatusLabel->setText("Confirm OBJ dimensions.");
   ObjSizeDialog tDialog(ObjSize{aExtent, aDeclared}, mFileName, this);
   if (tDialog.exec() != QDialog::Accepted)
   {
      mCanceled = true;
   }
   mWorker.answerObjSize(mCanceled ? 0 : tDialog.scale());
}

void MainWindow::populatePlateMenu()
{
   mPlateButton->setVisible(mProject.mPlates.size() > 1);
   QMenu *tMenu = mPlateButton->menu();
   tMenu->clear();
   if (mProject.mPlates.size() < 2)
   {
      return;
   }
   const QString tTitle = mProject.mPlates.value(mProject.mPlate);
   mPlateButton->setText(fontMetrics().elidedText(tTitle, Qt::ElideRight, 250).replace("&", "&&"));
   mPlateButton->setToolTip(tTitle + " — switch build plate");
   for (int tI : mProject.mPlates.keys())
   {
      QAction *tItem = tMenu->addAction(QString(mProject.mPlates.value(tI)).replace("&", "&&"));
      tItem->setData(tI);
      tItem->setCheckable(true);
      tItem->setChecked(tI == mProject.mPlate);
      tItem->setEnabled(tI != mProject.mPlate);
   }
}

void MainWindow::loadPlate(const Project &aProject, int aPlate)
{
   mExpectedDigest = aProject.mDigest;
   startOperation(aProject.mPath, false);
   mWorker.begin(aProject.mPath, Project(), Mapping(), Palette(), PartEdits(), aPlate);
}

void MainWindow::switchPlate(QAction *aAction)
{
   const int tPlate = aAction->data().toInt();
   aAction->setChecked(tPlate == mProject.mPlate);
   if (mBusy || !mProject.mPlates.contains(tPlate) || tPlate == mProject.mPlate)
   {
      return;
   }
   mSwitchingPlate = true;
   mOpenedFromDialog = false;
   loadPlate(mProject, tPlate);
}

bool MainWindow::prepareDraft(int aPlate, PlateDraft &aDraft)
{
   if (!mSwitchingPlate)
   {
      mDrafts.clear();
      return true;
   }
   aDraft = mDrafts.value(aPlate);
   bool tRemoved = !ColorMix::valid(aDraft.mMixes, mToolCount);
   if (tRemoved)
   {
      aDraft.mMixes = QJsonArray();
   }
   for (int &tTool : aDraft.mMap)
   {
      if (tTool > aDraft.mPhysical)
      {
         const int tVirtual = tTool - aDraft.mPhysical;
         tTool = tVirtual <= aDraft.mMixes.size() ? mToolCount + tVirtual : 0;
         continue;
      }
      if (tTool > mToolCount)
      {
         tRemoved = true;
         tTool = 0;
      }
   }
   PartEdits::iterator tIt = aDraft.mEdits.begin();
   while (tIt != aDraft.mEdits.end())
   {
      if (tIt.value() > aDraft.mPhysical && !aDraft.mMixes.isEmpty())
      {
         tIt.value() += mToolCount - aDraft.mPhysical;
         ++tIt;
      }
      else if (tIt.value() > mToolCount || tIt.value() > aDraft.mPhysical)
      {
         tIt = aDraft.mEdits.erase(tIt);
         tRemoved = true;
      }
      else
      {
         ++tIt;
      }
   }
   if (tRemoved &&
       QMessageBox::question(this, "Printer has fewer slots",
                             "This plate uses unavailable slots. Clear those mappings and return affected parts "
                             "to their source assignments?",
                             QMessageBox::Yes | QMessageBox::No, QMessageBox::No) != QMessageBox::Yes)
   {
      return false;
   }
   mDrafts[mProject.mPlate] = PlateDraft{mComparison->sourceColors(), mComparison->mapping(), mComparison->edits(),
                                         mComparison->mixes(), mToolCount};
   return true;
}

void MainWindow::startOperation(const QString &aPath, bool aSaving)
{
   mDismiss.stop();
   mSaving = aSaving;
   mCanceled = false;
   mStop->setEnabled(true);
   mStop->setText(aSaving ? "Cancel save" : "Cancel loading");
   mFileName = QFileInfo(aPath).fileName();
   mProgress->setAccessibleName(aSaving ? "Remapping and saving 3MF" : "Opening model");
   setBusy(true);
   showProgress(0, aSaving ? "Copying and checking the original" : "Checking the project file");
}

void MainWindow::setBusy(bool aBusy)
{
   mBusy = aBusy;
   setAcceptDrops(!aBusy);
   mBody->setEnabled(!aBusy);
   // Keep completion visible even when a small project takes less than one frame.
   if (aBusy)
   {
      mProgress->show();
   }
   else if (mProgress->value() == 100)
   {
      mDismiss.start(1000);
   }
   else
   {
      mProgress->hide();
   }
   mStop->setVisible(aBusy);
}

void MainWindow::showProgress(int aPercent, const QString &aStage)
{
   if (mBusy && !mCanceled)
   {
      mProgress->setValue(aPercent);
      mStatusLabel->setText(QString("%1%  ·  %2  —  %3").arg(aPercent).arg(aStage, mFileName));
   }
}

void MainWindow::cancelOperation()
{
   if (!mBusy || mCanceled || mWaitingForPreview)
   {
      return;
   }
   mCanceled = true;
   mStop->setEnabled(false);
   mStatusLabel->setText(mSaving ? "Canceling save…" : "Canceling load…");
   mWorker.requestInterruption();
}

//----------------------------------------------------------------------------
/** @brief Report the worker outcome after the atomic commit decision. */
//----------------------------------------------------------------------------
void MainWindow::finishSave(const QString &aError)
{
   // A cancellation request can arrive after the atomic commit. The
   // worker knows whether it actually stopped before replacing the file.
   if (mWorker.stopped())
   {
      mStatusLabel->setText("Save canceled. The destination was left unchanged.");
   }
   else if (!aError.isEmpty())
   {
      mStatusLabel->setText("Could not save " + mFileName);
   }
   else
   {
      rememberDirectory("dialogs/saveDirectory", mOutput);
      mProgress->setValue(100);
      mStatusLabel->setText("Saved " + mOutput +
                            " — verify the printer profile, materials and sliced preview in PrusaSlicer.");
   }
   setBusy(false);
   if (!aError.isEmpty())
   {
      QMessageBox::critical(this, "Save failed", aError);
   }
}

//----------------------------------------------------------------------------
/** @brief Install the loaded scene and restore the selected plate draft. */
//----------------------------------------------------------------------------
void MainWindow::displayProject(Project &aLoaded, const PlateDraft &aDraft)
{
   // The worker has finished. Publish the rendering stage before the
   // GUI thread starts preparing the new scene and its first frame.
   mWaitingForPreview = true;
   mStop->setEnabled(false);
   showProgress(99, aLoaded.mScene.mFaces.isEmpty() ? "Preparing preview notice"
                                                    : "Rendering original and mapped previews");
   mProgress->repaint();
   mStatusLabel->repaint();
   mProject = std::move(aLoaded);
   mComparison->setOptics(mProject.mOptics, mOpticalMode->isChecked());
   mBuildAxis->setCurrentIndex(2);
   mLayerHeight->setValue(mProject.mOptics.mHeight > 0 ? mProject.mOptics.mHeight : .15);
   updateLayers();
   refreshPrinterTarget();
   populatePlateMenu();
   if (mOpenedFromDialog)
   {
      rememberDirectory("dialogs/openDirectory", mProject.mPath);
   }
   cancelAssignment();
   mInputPathEdit->setText(QFileInfo(mProject.mPath).fileName());
   mInputPathEdit->setToolTip(mProject.mPath);
   const QJsonArray tRecipes =
       mSwitchingPlate ? aDraft.mMixes
                       : ColorMix::fit(mProject, mProject.mColors, rack(), mProject.mMixes, mComparison->optics());
   mComparison->initializeMixes(ColorMix::valid(tRecipes, mToolCount) ? tRecipes : QJsonArray());
   setVisibleSourceTools(mProject.mUsed);
   refreshTargetDropdowns(true);
   for (ToolSlot &tSlot : mSourceTools)
   {
      if (!aDraft.mMap.contains(tSlot.mNumber))
      {
         continue;
      }
      tSlot.mColor = aDraft.mSources.value(tSlot.mNumber);
      updateButtonAppearance(tSlot, false);
      QSignalBlocker tBlock(tSlot.mTargetCombo);
      tSlot.mTargetCombo->setCurrentIndex(aDraft.mMap.value(tSlot.mNumber) - 1);
   }
   mComparison->setScene(mProject.mScene, aDraft.mEdits);
   updatePreview();
}

void MainWindow::finishOperation()
{
   // The finished signal schedules this slot. Join before moving the snapshot
   // so the worker no longer owns any state used by the preview.
   mWorker.wait();
   Project tLoaded = mWorker.takeResult();
   QString tError = mWorker.error();
   if (mSaving)
   {
      finishSave(tError);
      return;
   }
   if (!mExpectedDigest.isEmpty() && !mCanceled && tError.isEmpty() && tLoaded.mDigest != mExpectedDigest)
   {
      tError = "The project changed on disk. Reopen it to update the plate list.";
   }
   if (!mCanceled && tError.isEmpty() && tLoaded.needsPlate())
   {
      mProgress->hide();
      mStop->hide();
      mStatusLabel->setText("Choose a build plate.");
      const int tChoice = choosePlate(this, tLoaded);
      if (tChoice > 0 && !mCanceled)
      {
         loadPlate(tLoaded, tChoice);
         return;
      }
      mCanceled = true;
   }
   PlateDraft tDraft;
   if (!mCanceled && tError.isEmpty() && !prepareDraft(tLoaded.mPlate, tDraft))
   {
      mCanceled = true;
   }
   if (!mCanceled && tError.isEmpty())
   {
      displayProject(tLoaded, tDraft);
      return;
   }
   mStatusLabel->setText(mCanceled ? "Load canceled." : "Could not load " + mFileName);
   setBusy(false);
   if (!mCanceled && !tError.isEmpty())
   {
      QMessageBox::warning(this, "Could not open project", tError);
   }
}

void MainWindow::finishPreview()
{
   // A camera repaint can also reach this slot. Only the first frame of an
   // outstanding load may complete the operation and dismiss progress.
   if (!mWaitingForPreview)
   {
      return;
   }
   mWaitingForPreview = false;
   QString tRenderer = tr("Renderer: CPU");
   if (mProject.mScene.mFaces.isEmpty())
   {
      tRenderer = tr("Preview unavailable");
   }
#ifdef INDX_METAL
   else if (mComparison->usingGpu())
   {
      tRenderer = tr("Renderer: Apple Metal");
   }
#elif defined(INDX_D3D11)
   else if (mComparison->usingGpu())
   {
      tRenderer = tr("Renderer: Direct3D 11");
   }
#elif defined(INDX_OPENGL)
   else if (mComparison->usingGpu())
   {
      tRenderer = tr("Renderer: OpenGL");
   }
#endif
   mComparison->setToolTip(tRenderer + tr("\nDrag to rotate, scroll to zoom, Shift-drag to pan."));
   mAutoMatchBtn->setEnabled(true);
   mMatchMode->setEnabled(true);
   mResetMapping->setEnabled(true);
   setStage(Stage::Mapping);
   mStatusLabel->setText(
       !mProject.mMixes.isEmpty() && mComparison->mixes().isEmpty()
           ? "ColorMix needs more physical slots. Choose a compatible profile and reopen, or map the virtual sources "
             "manually."
       : !mComparison->mixes().isEmpty()
           ? "ColorMix is active. V tools use your loaded spool colors. Review the recipes before saving."
       : mComparison->mapping().values().contains(0) ? "Some source colors are unknown. Choose a printer tool for each "
                                                       "blank row before saving."
       : !mProject.mSuggestedColors.isEmpty() ? "Suggested colors fill missing file colors. Edit the swatches and run "
                                                "Auto-match, or choose printer tools manually."
       : mProject.mMultiplePlates ? QString("Plate %1 only. Use the plate menu beside the filename to switch plates. "
                                            "Review colors and bed placement.")
                                        .arg(mProject.mPlate)
       : mProject.mVertexColors
           ? "Vertex gradients approximated with four painted regions per face. Review the preview before saving."
       : mProject.needsConversion()
           ? mProject.mFormatName + " matched to this printer. Review the colors before saving a PrusaSlicer 3MF."
       : mSourceTools.isEmpty() || mSourceTools.last().mNumber <= mToolCount
           ? "Choose a source color or click Original, then pick a spool. Click a color circle or pencil to edit "
             "colors."
           : "Sources beyond the printer count start on the nearest spool. Review assignments "
             "or run Auto-match colors.");
   if (!mProject.mImportNote.isEmpty())
   {
      mStatusLabel->setText(mProject.mImportNote);
   }
   mProgress->setValue(100);
   setBusy(false);
}
} // namespace ColorMapper

// UNCLASSIFIED
