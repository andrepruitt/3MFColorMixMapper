// UNCLASSIFIED
// Copyright (c) 2026 Salt City Software
//------------------------------------------------------------------------------
/**
 * @file MainWindowLoading.cpp
 * @brief Connect background file operations to the preview lifecycle.
 * @date 2026-12-25
 *
 * @details Opening a multi-plate file can require two worker passes. The worker can first return an
 *    inventory for plate selection. A second pass reads the selected plate. The saved digest prevents
 *    applying an old inventory to a changed file. The GUI owns the final rendering step.
 *    finishOperation() can install a scene while the progress display is still active. finishPreview()
 *    closes that interval after painting.
 *
 * @param None. Inputs are documented on the individual functions.
 *
 * @return No file-level return value.
 */
//------------------------------------------------------------------------------

#include "MainWindow.hpp"
#ifdef MAPPER_STORE
#include "StoreAccess.hpp"
#endif
#include "ObjSizeDialog.hpp"

namespace ColorMapper
{
#ifdef MAPPER_STORE
//------------------------------------------------------------------------------
/**
 * @brief Open the offline sample included in the signed app.
 * @details Use the normal asynchronous reader and retain the user's Open folder.
 * @param None.
 * @return None.
 */
//------------------------------------------------------------------------------
void MainWindow::openReviewSample()
{
   openProject(QCoreApplication::applicationDirPath() + "/../Resources/Review.3mf");
}
#endif

//------------------------------------------------------------------------------
/**
 * @brief Start reading a new project without blocking the GUI.
 *
 * @details Opening a new document clears any pending plate-switch identity check.
 *
 * @param aName Input archive path.
 * @param aFromDialog Whether to remember the chosen directory.
 *
 * @return None.
 */
//------------------------------------------------------------------------------
void MainWindow::openProject(const QString &aName, bool aFromDialog)
{
   if (!mBusy && !aName.isEmpty())
   {
#ifdef MAPPER_STORE
      // Obtain permission on the GUI thread before dispatching the importer.
      if (!StoreAccess::prepareInput(this, aName))
      {
         return;
      }
#endif
      mSwitchingPlate = false;
      mExpectedDigest.clear();
      mOpenedFromDialog = aFromDialog;
      startOperation(aName, false);
      mWorker.begin(aName);
   }
}

//------------------------------------------------------------------------------
/**
 * @brief Confirm physical dimensions before publishing a new project.
 *
 * @details The GUI supplies one scale factor to the worker and must also wake it on cancellation.
 *
 * @param aExtent Referenced OBJ vertex bounds.
 * @param aDeclared Source unit from the file, if present.
 *
 * @return None.
 */
//------------------------------------------------------------------------------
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
   mWorker.answerObjSize(mCanceled ? 0 : tDialog.scale(), tDialog.yUp());
}

//------------------------------------------------------------------------------
/**
 * @brief List occupied plates and mark the current one.
 *
 * @details Menu actions carry actual plate IDs even when numbering is sparse.
 *
 * @param None.
 *
 * @return None.
 */
//------------------------------------------------------------------------------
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

//------------------------------------------------------------------------------
/**
 * @brief Request a single occupied plate from the open project.
 *
 * @details A chosen plate reuses the input path while replacing the visible scene.
 *
 * @param aProject Project being processed.
 * @param aPlate Negative to request a plate list, zero for the default or a positive plate ID.
 *
 * @return None.
 */
//------------------------------------------------------------------------------
void MainWindow::loadPlate(const Project &aProject, int aPlate)
{
   mExpectedDigest = aProject.mDigest;
   startOperation(aProject.mPath, false);
   mWorker.begin(aProject.mPath, Project(), Mapping(), Palette(), PartEdits(), aPlate);
}

//------------------------------------------------------------------------------
/**
 * @brief Switch plates while retaining the current draft.
 *
 * @details The outgoing edits must remain available if the user comes back to this plate.
 *
 * @param aAction Menu command selected by the user.
 *
 * @return None.
 */
//------------------------------------------------------------------------------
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

//------------------------------------------------------------------------------
/**
 * @brief Keep drafts only for this open archive.
 *
 * @details Never carry leaf IDs to a different file, even if its plate names or path happen to match.
 *    The stored digest prevents a draft being attached to a changed archive.
 *
 * @param aPlate Negative to request a plate list, zero for the default or a positive plate ID.
 * @param aDraft Staged changes.
 *
 * @return True if the plate draft can be restored.
 */
//------------------------------------------------------------------------------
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
   // Reconcile whole-tool destinations with the current physical slot count.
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
   // Recheck individual paint overrides separately because they can reference different recipes.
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
   // Let the user decline a switch that would discard work.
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

//------------------------------------------------------------------------------
/**
 * @brief Initialize progress and lock conflicting controls.
 *
 * @details Initialize the progress state before the worker can send its first update.
 *
 * @param aPath File path.
 * @param aSaving True for a save operation.
 *
 * @return None.
 */
//------------------------------------------------------------------------------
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

//------------------------------------------------------------------------------
/**
 * @brief Synchronize control availability with file activity.
 *
 * @details Disable conflicting actions while leaving the cancellation path available.
 *
 * @param aBusy Whether a file operation is running.
 *
 * @return None.
 */
//------------------------------------------------------------------------------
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

//------------------------------------------------------------------------------
/**
 * @brief Display the latest worker stage and percentage.
 *
 * @details The final part of the load includes rendering the newly installed model.
 *
 * @param aPercent Progress from 0 to 100.
 * @param aStage Description of the current operation.
 *
 * @return None.
 */
//------------------------------------------------------------------------------
void MainWindow::showProgress(int aPercent, const QString &aStage)
{
   if (mBusy && !mCanceled)
   {
      mProgress->setValue(aPercent);
      mStatusLabel->setText(QString("%1%  ·  %2  —  %3").arg(aPercent).arg(aStage, mFileName));
   }
}

//------------------------------------------------------------------------------
/**
 * @brief Request cancellation of the active file operation.
 *
 * @details Cancellation is cooperative and must also release a worker waiting for a dialog.
 *
 * @param None.
 *
 * @return None.
 */
//------------------------------------------------------------------------------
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

//------------------------------------------------------------------------------
/**
 * @brief Report the worker outcome after the atomic commit decision.
 *
 * @details A completed commit takes priority over a cancellation that arrived afterward.
 *
 * @param aError Worker failure text, empty on success or cancellation.
 *
 * @return None.
 */
//------------------------------------------------------------------------------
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
      // Show the completed review again, including its Save button and editable mapping.
      setBusy(false);
      setStage(Stage::Review);
      QString tAdvice = "Use the layer height from your printer preset.";
      if (!mProject.needsConversion() && mProject.mOptics.mHeight > 0)
      {
         tAdvice = QString("Project layer height: %1 mm. Check it against the selected nozzle.")
                       .arg(mProject.mOptics.mHeight, 0, 'g', 6);
      }
      else if (mProject.mOutputTarget == "Prusa CORE One INDX 8T HF0.4 nozzle")
      {
         tAdvice = "For this INDX 0.4 mm nozzle, try 0.15 mm.";
      }
      mStatusLabel->setText(QString("Saved %1. Preview thickness is display only. "
                                    "PrusaSlicer → Print Settings → Layers and perimeters → Layer height. %2")
                                .arg(mOutput, tAdvice));
      mSaving = false;
      return;
   }
   mSaving = false;
   setBusy(false);
   if (!aError.isEmpty())
   {
      QMessageBox::critical(this, "Save failed", aError);
   }
}

//------------------------------------------------------------------------------
/**
 * @brief Install the loaded scene and restore the selected plate draft.
 *
 * @details Restore the selected plate's working state only after the new scene is available.
 *
 * @param aLoaded Completed project moved into the window.
 * @param aDraft Saved mapping, palette and part overrides for the chosen plate.
 *
 * @return None.
 */
//------------------------------------------------------------------------------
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
   // Start each plate with independent display and print-scale heights.
   {
      const QSignalBlocker tAxis(mBuildAxis);
      mBuildAxis->setCurrentIndex(1);
      // Let updateLayers apply the new plate's height even between two print simulations.
      mSimulating = false;
      mDisplayHeight = LayerPreview::DefaultHeight;
      mSimulationHeight = mProject.mOptics.mHeight > 0 ? mProject.mOptics.mHeight : .15;
   }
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
      // Reflect the current state in the controls without recording another user edit.
      QSignalBlocker tBlock(tSlot.mTargetCombo);
      tSlot.mTargetCombo->setCurrentIndex(aDraft.mMap.value(tSlot.mNumber) - 1);
   }
   // Install geometry before asking for the first complete comparison frame.
   mComparison->setScene(mProject.mScene, aDraft.mEdits);
   updatePreview();
}

//------------------------------------------------------------------------------
/**
 * @brief Handle completion on the GUI thread.
 *
 * @details A successful load remains busy until the first preview frame has been painted. A first pass
 *    can yield a plate inventory instead of a printable scene.
 *
 * @param None.
 *
 * @return None.
 */
//------------------------------------------------------------------------------
void MainWindow::finishOperation()
{
   // The finished signal schedules this slot. Join before moving the snapshot
   // so the worker no longer owns any state used by the preview.
   mWorker.wait();
   Project tLoaded = mWorker.takeResult();
   QString tError = mWorker.error();
   if (mSaving)
   {
#ifdef MAPPER_STORE
      StoreAccess::finishOutput();
#endif
      finishSave(tError);
      return;
   }
   if (!mExpectedDigest.isEmpty() && !mCanceled && tError.isEmpty() && tLoaded.mDigest != mExpectedDigest)
   {
      tError = "The project changed on disk. Reopen it to update the plate list.";
   }
   // A successful inventory read may still require a plate choice.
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
   // Prepare reusable edits before replacing the active document.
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

//------------------------------------------------------------------------------
/**
 * @brief Complete the load after the two panes have been drawn.
 *
 * @details The window can return to idle after the preview has painted both panes.
 *
 * @param None.
 *
 * @return None.
 */
//------------------------------------------------------------------------------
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
   // Surface import limitations after the model is visible.
   if (!mProject.mImportNote.isEmpty())
   {
      mStatusLabel->setText(mProject.mImportNote);
   }
   mProgress->setValue(100);
   setBusy(false);
}
} // namespace ColorMapper

// UNCLASSIFIED
