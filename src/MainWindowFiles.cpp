// UNCLASSIFIED
// Copyright (c) 2026 Salt City Software
/** @file MainWindowFiles.cpp */

#include "MainWindow.hpp"

namespace ColorMapper
{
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

void MainWindow::matchModeChanged()
{
   if (mBusy || mProject.mPath.isEmpty())
   {
      return;
   }
   cancelAssignment();
   runMatch(true);
}

void MainWindow::autoMatchClosestColors()
{
   cancelAssignment();
   runMatch(false);
}

void MainWindow::runMatch(bool aReset)
{
   Palette tSource;
   for (int tI : mActiveSourceTools)
   {
      tSource[tI] = mSourceTools.at(mSourceRows.value(tI)).mColor;
   }
   try
   {
      const ColorMix::Mode tMode = static_cast<ColorMix::Mode>(mMatchMode->currentData().toInt());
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

void MainWindow::rememberDirectory(const QString &aKey, const QString &aFile)
{
   QSettings tSettings(QSettings::defaultFormat(), QSettings::UserScope, "Salt City Software", MAPPER_APP_NAME);
   tSettings.setValue(aKey, QFileInfo(aFile).absolutePath());
}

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

void MainWindow::closeEvent(QCloseEvent *aEvent)
{
   saveWindowLayout();
   QWidget::closeEvent(aEvent);
}

void MainWindow::dragEnterEvent(QDragEnterEvent *aEvent)
{
   if (!droppedProject(aEvent->mimeData()).isEmpty())
   {
      aEvent->acceptProposedAction();
   }
}

void MainWindow::dropEvent(QDropEvent *aEvent)
{
   const QString tFile = droppedProject(aEvent->mimeData());
   if (!tFile.isEmpty())
   {
      aEvent->acceptProposedAction();
      openProject(tFile);
   }
}

MainWindow::~MainWindow()
{
   mWorker.requestInterruption();
   mWorker.wait();
}
} // namespace ColorMapper

// UNCLASSIFIED
