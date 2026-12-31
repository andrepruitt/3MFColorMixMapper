// UNCLASSIFIED
// Copyright (c) 2026 Salt City Software
//------------------------------------------------------------------------------
/**
 * @file MainWindowProfiles.cpp
 * @brief Manage named printer profiles from the main window.
 * @date 2026-12-25
 *
 * @details Stage changes until the user accepts any loss of incompatible assignments. Rebuild the
 *    selector from the active profile on undo.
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

namespace ColorMapper
{
//------------------------------------------------------------------------------
/**
 * @brief Show the application version, purpose and developer.
 *
 * @details The displayed build version comes from the application metadata supplied by CMake.
 *
 * @param None.
 *
 * @return None.
 */
//------------------------------------------------------------------------------
void MainWindow::showAbout()
{
   QMessageBox::about(this, "About 3MFColorMixMapper",
                      QString("<b>3MFColorMixMapper</b> &nbsp; Version %1<p>"
                              "Preview and remap 3MF and OBJ colors to your printer’s loaded filaments.</p>"
                              "<p>Developed by Salt City Software</p>")
                          .arg(QApplication::applicationVersion()));
}

//------------------------------------------------------------------------------
/**
 * @brief Change only the active profile and keep the change in the undo history.
 *
 * @details Store the choice on the selected printer so switching profiles cannot transfer a tower
 *    override.
 *
 * @param aIndex Index of the chosen wipe tower policy.
 *
 * @return None.
 */
//------------------------------------------------------------------------------
void MainWindow::setWipeTower(int aIndex)
{
   if (aIndex < 0)
   {
      return;
   }
   PrinterProfiles tProfiles = mComparison->profiles();
   tProfiles.mPrinters[tProfiles.mActive].mTowerMode = WipeTowerMode(mWipeTower->itemData(aIndex).toInt());
   mComparison->configureProfiles(mComparison->sourceColors(), tProfiles);
}

//------------------------------------------------------------------------------
/**
 * @brief Rebuild from the authoritative state after edits, undo and redo.
 *
 * @details Block selection signals while reconstructing the list and the active tower option.
 *
 * @param None.
 *
 * @return None.
 */
//------------------------------------------------------------------------------
void MainWindow::syncProfileList()
{
   const PrinterProfiles &tProfiles = mComparison->profiles();
   const QSignalBlocker tTowerBlock(mWipeTower);
   const WipeTowerMode tMode = tProfiles.mPrinters.at(tProfiles.mActive).mTowerMode;
   mWipeTower->setCurrentIndex(mWipeTower->findData(int(tMode)));
   QSignalBlocker tBlock(mProfile);
   mProfile->clear();
   for (const PrinterProfile &tPrinter : tProfiles.mPrinters)
   {
      mProfile->addItem(tPrinter.mName +
                        QString("  ·  %1 slot%2").arg(tPrinter.mCount).arg(tPrinter.mCount == 1 ? "" : "s"));
      mProfile->setItemData(mProfile->count() - 1,
                            tPrinter.mTargetId.isEmpty() ? QString("Keep original printer") : tPrinter.mTargetId,
                            Qt::ToolTipRole);
   }
   mProfile->setCurrentIndex(tProfiles.mActive);
   mProfile->setToolTip(mProfile->currentText() + "\nUse Manage to edit profiles");
   mDeleteProfile->setEnabled(tProfiles.mPrinters.size() > 1);
}

//------------------------------------------------------------------------------
/**
 * @brief Import or export profiles chosen from the profile menu.
 *
 * @details Keep imported records in a draft until the user accepts the merge summary.
 *
 * @param aAction Menu command selected by the user.
 *
 * @return None.
 */
//------------------------------------------------------------------------------
void MainWindow::transferProfiles(QAction *aAction)
{
   const bool tImport = aAction == mImportProfiles;
   const bool tAll = aAction == mExportAll;
   const QString tDirectory = tImport ? "dialogs/importProfiles" : "dialogs/exportProfiles";
   // Keep the dialog local so a canceled selection leaves the document unchanged.
   QFileDialog tDialog(this);
   tDialog.setWindowTitle(tImport ? "Import printer profiles"
                          : tAll  ? "Export all printer profiles"
                                  : "Export current printer profile");
   tDialog.setAcceptMode(tImport ? QFileDialog::AcceptOpen : QFileDialog::AcceptSave);
   tDialog.setFileMode(tImport ? QFileDialog::ExistingFile : QFileDialog::AnyFile);
   tDialog.setDirectory(dialogDirectory(tDirectory));
   tDialog.setNameFilter("3MFColorMixMapper profiles (*.json *.JSON)");
   tDialog.setDefaultSuffix("json");
   if (!tImport)
   {
      tDialog.selectFile(tAll ? "3MFColorMixMapper-Profiles.json" : "3MFColorMixMapper-Profile.json");
   }
   if (tDialog.exec() != QDialog::Accepted || tDialog.selectedFiles().isEmpty())
   {
      return;
   }
   // Use the accepted path for both the operation and the next folder suggestion.
   const QString tPath = tDialog.selectedFiles().first();
   const PrinterProfiles &tProfiles = mComparison->profiles();
   try
   {
      if (!tImport)
      {
         if (!tPath.endsWith(".json", Qt::CaseInsensitive))
         {
            QMessageBox::warning(this, "Export profiles", "Use a filename ending in .json.");
            return;
         }
#ifdef MAPPER_STORE
         if (!StoreAccess::prepareOutput(this, tPath))
         {
            return;
         }
#endif
         ProfileTransfer::write(tPath, tProfiles, tAll);
#ifdef MAPPER_STORE
         StoreAccess::finishOutput();
#endif
         rememberDirectory(tDirectory, tPath);
         mStatusLabel->setText(QString("Exported %1 printer profile(s) to %2.")
                                   .arg(tAll ? tProfiles.mPrinters.size() : 1)
                                   .arg(QFileInfo(tPath).fileName()));
         return;
      }

      ProfileTransfer::Import tDraft = ProfileTransfer::read(tPath, tProfiles);
      rememberDirectory(tDirectory, tPath);
      if (tDraft.mAdded.isEmpty())
      {
         QMessageBox::information(this, "Import profiles", "All profiles are already saved on this computer.");
         return;
      }
      const QString tPreferred = tDraft.mProfiles.mPrinters.at(tDraft.mPreferred).mName;
      QMessageBox tConfirm(QMessageBox::Question, "Import printer profiles",
                           QString("Add %1 profile(s)? Existing profiles will be kept.").arg(tDraft.mAdded.size()),
                           QMessageBox::Ok | QMessageBox::Cancel, this);
      tConfirm.setTextFormat(Qt::PlainText);
      tConfirm.button(QMessageBox::Ok)->setText("Import");
      tConfirm.setInformativeText(QString("Renamed to avoid conflicts: %1\nAlready saved: %2\n\n%3")
                                      .arg(tDraft.mRenamed)
                                      .arg(tDraft.mSkipped)
                                      .arg(tDraft.mAdded.mid(0, 5).join("\n")));
      if (tDraft.mAdded.size() > 5)
      {
         tConfirm.setDetailedText(tDraft.mAdded.join("\n"));
      }
      QCheckBox *tSwitch = new QCheckBox("Switch to " + QString(tPreferred).replace("&", "&&"));
      tConfirm.setCheckBox(tSwitch);
      if (tConfirm.exec() != QMessageBox::Ok)
      {
         return;
      }
      if (tSwitch->isChecked())
      {
         tDraft.mProfiles.mActive = tDraft.mPreferred;
      }
      applyProfileChange(tDraft.mProfiles);
   }
   catch (const std::exception &tAError)
   {
#ifdef MAPPER_STORE
      if (!tImport)
      {
         StoreAccess::finishOutput();
      }
#endif
      QMessageBox::warning(this, tImport ? "Import failed" : "Export failed", QString::fromUtf8(tAError.what()));
   }
}

//------------------------------------------------------------------------------
/**
 * @brief Prompt for a unique profile name and apply the requested edit.
 *
 * @details Renaming preserves the existing rack. Duplication starts with a copy and creation starts
 *    with defaults.
 *
 * @param aProfiles Working copy of the printer collection.
 * @param aCurrent Active profile before editing.
 * @param aCreate True to start a new profile with default colors.
 * @param aRename True to rename in place. With both flags false the profile is duplicated.
 *
 * @return None.
 */
//------------------------------------------------------------------------------
void MainWindow::editProfile(PrinterProfiles &aProfiles, const PrinterProfile &aCurrent, bool aCreate, bool aRename)
{
   QDialog tDialog(this);
   tDialog.setWindowTitle(aCreate   ? "Create printer profile"
                          : aRename ? "Rename printer profile"
                                    : "Duplicate printer profile");
   QFormLayout tForm(&tDialog);
   QLineEdit tName;
   tName.setMinimumWidth(260);
   tName.setMaxLength(64);
   // Start a rename with the current name and suggest a distinct name for a copy.
   if (aRename)
   {
      tName.setText(aCurrent.mName);
   }
   else if (!aCreate)
   {
      QString tCopy = aCurrent.mName.left(59) + " copy";
      for (int tI = 2; aProfiles.contains(tCopy); ++tI)
      {
         const QString tSuffix = QString(" copy %1").arg(tI);
         tCopy = aCurrent.mName.left(64 - tSuffix.size()) + tSuffix;
      }
      tName.setText(tCopy);
   }
   tName.selectAll();
   tForm.addRow("Profile name", &tName);
   // Only new profiles choose a tool count here. Copies inherit the complete rack.
   QSpinBox tCount;
   tCount.setRange(1, Project::MaxTools);
   tCount.setValue(aCurrent.mCount);
   if (aCreate)
   {
      tForm.addRow("Filament slots", &tCount);
      tForm.addRow(new QLabel("Starts with default colors and uses the printer from each 3MF."));
   }
   QDialogButtonBox tButtons(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
   tButtons.button(QDialogButtonBox::Ok)->setText(aCreate ? "Create" : aRename ? "Rename" : "Duplicate");
   connect(&tButtons, &QDialogButtonBox::accepted, &tDialog, &QDialog::accept);
   connect(&tButtons, &QDialogButtonBox::rejected, &tDialog, &QDialog::reject);
   tForm.addRow(&tButtons);
   QString tNewName;
   // Keep the entered values available for correction if the name fails validation.
   while (tDialog.exec() == QDialog::Accepted)
   {
      tNewName = tName.text().trimmed();
      if (!tNewName.isEmpty() && !aProfiles.contains(tNewName, aRename ? aProfiles.mActive : -1))
      {
         if (aRename)
         {
            aProfiles.mPrinters[aProfiles.mActive].mName = tNewName;
         }
         else
         {
            PrinterProfile tNew =
                aCreate ? PrinterProfile{tNewName, "custom", tCount.value(), mDefaultColors, QString()} : aCurrent;
            tNew.mName = tNewName;
            aProfiles.mActive = aProfiles.mPrinters.size();
            aProfiles.mPrinters.append(tNew);
         }
         applyProfileChange(aProfiles);
         return;
      }
      QMessageBox::warning(this, "Profile name", "Enter a unique name of 1 to 64 characters.");
      tName.selectAll();
      tName.setFocus();
   }
}

//------------------------------------------------------------------------------
/**
 * @brief Stage the entire change until all prompts have been accepted.
 *
 * @details Only the selected action determines which record is edited or exported.
 *
 * @param aAction Menu command selected by the user.
 *
 * @return None.
 */
//------------------------------------------------------------------------------
void MainWindow::manageProfile(QAction *aAction)
{
   if (aAction == mExportCurrent || aAction == mExportAll || aAction == mImportProfiles)
   {
      transferProfiles(aAction);
      return;
   }
   PrinterProfiles tProfiles = mComparison->profiles();
   const PrinterProfile tCurrent = tProfiles.mPrinters.at(tProfiles.mActive);
   if (aAction == mDeleteProfile)
   {
      if (tProfiles.mPrinters.size() <= 1)
      {
         return;
      }
      tProfiles.mPrinters.removeAt(tProfiles.mActive);
      if (tProfiles.mActive == tProfiles.mPrinters.size())
      {
         --tProfiles.mActive;
      }
      applyProfileChange(tProfiles, QString("Delete “%1” and switch to “%2”?")
                                        .arg(tCurrent.mName, tProfiles.mPrinters.at(tProfiles.mActive).mName));
      return;
   }

   const bool tCreate = aAction == mCreateProfile;
   const bool tRename = aAction == mRenameProfile;
   if (!tCreate && !tRename && aAction != mDuplicateProfile)
   {
      return;
   }

   editProfile(tProfiles, tCurrent, tCreate, tRename);
}

//------------------------------------------------------------------------------
/**
 * @brief Activate the requested printer after checking affected assignments.
 *
 * @details Reusing the active index should not create an undo command.
 *
 * @param aIndex Zero-based selection index.
 *
 * @return None.
 */
//------------------------------------------------------------------------------
void MainWindow::switchProfile(int aIndex)
{
   PrinterProfiles tProfiles = mComparison->profiles();
   if (aIndex < 0 || aIndex >= tProfiles.mPrinters.size() || aIndex == tProfiles.mActive)
   {
      return;
   }
   tProfiles.mActive = aIndex;
   applyProfileChange(tProfiles);
}

//------------------------------------------------------------------------------
/**
 * @brief Use the same loss checks for new profiles, deletions and ordinary switches.
 *
 * @details An incompatible rack can invalidate assignments and recipes. Confirm those consequences
 *    before committing.
 *
 * @param aProfiles Saved printers and active index.
 * @param aDelete Name of the profile being removed.
 *
 * @return None.
 */
//------------------------------------------------------------------------------
void MainWindow::applyProfileChange(const PrinterProfiles &aProfiles, const QString &aDelete)
{
   const int tCount = aProfiles.mPrinters.at(aProfiles.mActive).mCount;
   QStringList tWarnings;
   const bool tClearMixes = !ColorMix::valid(mComparison->mixes(), tCount);
   if (tCount < mToolCount || tClearMixes)
   {
      const int tLast = tClearMixes ? mToolCount + mComparison->mixes().size() : mToolCount;
      int tMappings = 0, tOverrides = 0;
      for (int tId : mComparison->mapping())
      {
         if (tId > tCount && tId <= tLast)
         {
            ++tMappings;
         }
      }
      for (int tId : mComparison->edits())
      {
         if (tId > tCount && tId <= tLast)
         {
            ++tOverrides;
         }
      }
      if (tMappings)
      {
         tWarnings << QString("Source mappings needing new destinations: %1").arg(tMappings);
      }
      if (tOverrides)
      {
         tWarnings << QString("Part overrides that will revert to their source: %1").arg(tOverrides);
      }
      if (tClearMixes)
      {
         tWarnings << "Incompatible ColorMix recipes will be cleared.";
      }
   }
   // Ask once about deletion and any assignments that would be lost.
   if (!aDelete.isEmpty() || !tWarnings.isEmpty())
   {
      QMessageBox tConfirm(
          QMessageBox::Question, aDelete.isEmpty() ? "Switch printer profile?" : "Delete printer profile?",
          aDelete.isEmpty() ? "Switch printer profiles?" : aDelete, QMessageBox::Yes | QMessageBox::Cancel, this);
      tConfirm.setTextFormat(Qt::PlainText);
      tConfirm.setInformativeText(tWarnings.join("\n"));
      tConfirm.setDefaultButton(QMessageBox::Cancel);
      if (tConfirm.exec() != QMessageBox::Yes)
      {
         mProfile->setCurrentIndex(mComparison->profiles().mActive);
         return;
      }
   }
   // Commit the fully checked profile collection as a single edit.
   mComparison->configureProfiles(mComparison->sourceColors(), aProfiles);
}
} // namespace ColorMapper

// UNCLASSIFIED
