// UNCLASSIFIED
// Copyright (c) 2026 Salt City Software
//------------------------------------------------------------------------------
/**
 * @file MainWindowFiles.cpp
 * @brief Handle file operations and automatic matching actions.
 * @date 2026-12-25
 *
 * @details File selection, dropped paths and saved directories feed the same window state. Matching
 *    decisions go through the undoable comparison model.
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
 * @brief Restore opening assignments and refresh the controls.
 *
 * @details Rebuild the baseline using the open project's assignments and the active rack.
 *
 * @param None.
 *
 * @return None.
 */
//------------------------------------------------------------------------------
void MainWindow::resetMapping()
{
   cancelAssignment();
   try
   {
      const bool tChanged = mComparison->resetMapping(mProject);
      mStatusLabel->setText(tChanged ? "Restored opening colors and mapping for this plate. Undo restores your edits."
                                     : "This plate already uses its default mapping.");
   }
   catch (const std::exception &tE)
   {
      QMessageBox::warning(this, "Reset mapping", QString::fromUtf8(tE.what()));
   }
}

//------------------------------------------------------------------------------
/**
 * @brief Reset and rematch after a change of policy.
 *
 * @details Changing the policy starts a fresh match and participates in undo history.
 *
 * @param None.
 *
 * @return None.
 */
//------------------------------------------------------------------------------
void MainWindow::matchModeChanged()
{
   if (mBusy || mProject.mPath.isEmpty())
   {
      return;
   }
   cancelAssignment();
   runMatch(true);
}

//------------------------------------------------------------------------------
/**
 * @brief Match the edited palette to the printer rack.
 *
 * @details Use the current policy while honoring edits to the source palette.
 *
 * @param None.
 *
 * @return None.
 */
//------------------------------------------------------------------------------
void MainWindow::autoMatchClosestColors()
{
   cancelAssignment();
   runMatch(false);
}

//------------------------------------------------------------------------------
/**
 * @brief Execute the selected matching policy and report any conflicts.
 *
 * @details Keep matching errors separate from successful changes to the history stack.
 *
 * @param aReset Whether to restore the opening state first.
 *
 * @return None.
 */
//------------------------------------------------------------------------------
void MainWindow::runMatch(bool aReset)
{
   // Restrict the match to tools used on the selected plate.
   Palette tSource;
   for (int tI : mActiveSourceTools)
   {
      tSource[tI] = mSourceTools.at(mSourceRows.value(tI)).mColor;
   }
   try
   {
      const ColorMix::Mode tMode = static_cast<ColorMix::Mode>(mMatchMode->currentData().toInt());
      // Check both recipes and part overrides before dropping virtual destinations.
      if (!aReset && tMode == ColorMix::Mode::Physical)
      {
         bool tCustom = false;
         for (const QJsonValue &tRecipe : mComparison->mixes())
         {
            tCustom |= !tRecipe.toObject().contains("id");
         }
         for (int tTarget : mComparison->edits())
         {
            tCustom |= tTarget > mToolCount;
         }
         if (tCustom && QMessageBox::question(
                            this, "Use physical colors only?",
                            "This removes custom blends and resets virtual part assignments to their source mapping. "
                            "You can undo this change. Continue?",
                            QMessageBox::Yes | QMessageBox::No, QMessageBox::No) != QMessageBox::Yes)
         {
            return;
         }
      }
      if (aReset)
      {
         mComparison->resetAndMatch(mProject, tMode);
      }
      else
      {
         mComparison->autoMatch(mProject, tSource, tMode);
      }
      // Count each virtual destination once even if multiple source colors share it.
      QSet<int> tVirtual;
      for (int tTarget : mComparison->mapping())
      {
         if (tTarget > mToolCount)
         {
            tVirtual.insert(tTarget);
         }
      }
      mStatusLabel->setText(
          tVirtual.isEmpty()
              ? "Matched to physical spools. Review the dropdowns before saving."
              : QString("Matched %1 source colors using %2 virtual tools. Review blends in Edit ColorMix.")
                    .arg(tSource.size())
                    .arg(tVirtual.size()));
   }
   catch (const std::exception &tE)
   {
      syncMatchMode();
      QMessageBox::warning(this, "Color matching", QString::fromUtf8(tE.what()));
   }
}

//------------------------------------------------------------------------------
/**
 * @brief A saved folder may have been moved or its drive disconnected.
 *
 * @details Open and Save As have independent keys so browsing for an input does not move the export
 *    folder.
 *
 * @param aKey Settings key for this dialog.
 *
 * @return Most recent accessible folder.
 */
//------------------------------------------------------------------------------
QString MainWindow::dialogDirectory(const QString &aKey) const
{
   QSettings tSettings(QSettings::defaultFormat(), QSettings::UserScope, "Salt City Software", MAPPER_APP_NAME);
   const QString tSaved = tSettings.value(aKey).toString();
   const QString tProject = mProject.mPath.isEmpty() ? QString() : QFileInfo(mProject.mPath).absolutePath();
   QString tPath = QDir::homePath();
   for (const QString &tCandidate : {tSaved, tProject})
   {
      const QFileInfo tFolder(tCandidate);
      if (!tCandidate.isEmpty() && tFolder.isDir() && tFolder.isReadable())
      {
         tPath = tCandidate;
         break;
      }
   }
   return tPath;
}

//------------------------------------------------------------------------------
/**
 * @brief Update only the dialog whose operation completed successfully.
 *
 * @details Remember the containing folder rather than a specific filename.
 *
 * @param aKey Settings key for this dialog.
 * @param aFile Selected file path.
 *
 * @return None.
 */
//------------------------------------------------------------------------------
void MainWindow::rememberDirectory(const QString &aKey, const QString &aFile)
{
   QSettings tSettings(QSettings::defaultFormat(), QSettings::UserScope, "Salt City Software", MAPPER_APP_NAME);
   tSettings.setValue(aKey, QFileInfo(aFile).absolutePath());
}

//------------------------------------------------------------------------------
/**
 * @brief Check dropped URLs before starting a project load.
 *
 * @details Validate the dropped URL before starting the same load path used by the picker.
 *
 * @param aData Input data.
 *
 * @return Local 3MF path or an empty string for an unsupported drop.
 */
//------------------------------------------------------------------------------
QString MainWindow::droppedProject(const QMimeData *aData)
{
   QString tPath;
   const QList<QUrl> tUrls = aData->urls();
   if (tUrls.size() == 1 && tUrls.first().isLocalFile())
   {
      const QString tFile = tUrls.first().toLocalFile();
      if ((tFile.endsWith(".3mf", Qt::CaseInsensitive) || tFile.endsWith(".obj", Qt::CaseInsensitive)) &&
          QFileInfo(tFile).isFile())
      {
         tPath = tFile;
      }
   }
   return tPath;
}

//------------------------------------------------------------------------------
/**
 * @brief Save the window layout before closing.
 *
 * @details Allow background work to stop before disposing of the window.
 *
 * @param aEvent Qt event being processed.
 *
 * @return None.
 */
//------------------------------------------------------------------------------
void MainWindow::closeEvent(QCloseEvent *aEvent)
{
   saveWindowLayout();
   QWidget::closeEvent(aEvent);
}

//------------------------------------------------------------------------------
/**
 * @brief Accept a supported project when the window is idle.
 *
 * @details Advertise acceptance only for a supported drop.
 *
 * @param aEvent Qt event being processed.
 *
 * @return None.
 */
//------------------------------------------------------------------------------
void MainWindow::dragEnterEvent(QDragEnterEvent *aEvent)
{
   if (!droppedProject(aEvent->mimeData()).isEmpty())
   {
      aEvent->acceptProposedAction();
   }
}

//------------------------------------------------------------------------------
/**
 * @brief Open the dropped project.
 *
 * @details Pass the accepted local file through the ordinary project-opening path.
 *
 * @param aEvent Qt event being processed.
 *
 * @return None.
 */
//------------------------------------------------------------------------------
void MainWindow::dropEvent(QDropEvent *aEvent)
{
   const QString tFile = droppedProject(aEvent->mimeData());
   if (!tFile.isEmpty())
   {
      aEvent->acceptProposedAction();
      openProject(tFile);
   }
}

//------------------------------------------------------------------------------
/**
 * @brief Release resources owned by MainWindow.
 *
 * @details The worker must stop before the widgets receiving its notifications are destroyed.
 *
 * @param None.
 *
 * @return No value is returned by a destructor.
 */
//------------------------------------------------------------------------------
MainWindow::~MainWindow()
{
   mWorker.requestInterruption();
   mWorker.wait();
}
} // namespace ColorMapper

// UNCLASSIFIED
