// UNCLASSIFIED
//------------------------------------------------------------------------------
/**
 * @file StoreAccess.mm
 * @brief Manage optional user-granted folder access in the Store sandbox.
 * @date 2026-12-27
 * @details A Qt file panel grants the selected item. An OBJ material library
 *    and an atomic replacement can require access to adjacent files as well.
 *    Retain only the last approved folder for each purpose in local settings.
 * @param None.
 * @return No file-level return value.
 */
//------------------------------------------------------------------------------
#include "StoreAccess.hpp"
#include <QApplication>
#include <QDir>
#include <QFileDialog>
#include <QFileInfo>
#include <QFile>
#include <QRegularExpression>
#include <QMenu>
#include <QAction>
#include <QUrl>
#include <QMessageBox>
#include <QSettings>
#include <QTemporaryFile>
#include <QTextBrowser>
#include <QDialog>
#include <QVBoxLayout>
#import <Foundation/Foundation.h>

namespace ColorMapper
{
namespace StoreAccess
{
namespace
{
//------------------------------------------------------------------------------
/**
 * @brief Hold one resolved security scope for the lifetime of an operation.
 * @details Pair each successful start with a stop on replacement or exit.
 *          A stored path alone never confers permission.
 * @param None.
 * @return Not applicable to a class.
 */
//------------------------------------------------------------------------------
class Folder
{
   NSURL *mUrl = nil;
   const char *mKey;
   bool mReadOnly;

public:
   //--------------------------------------------------------------------------
   /**
    * @brief Bind a permission to its settings entry.
    * @details Keep OBJ and output scopes independent.
    * @param aKey Persistent bookmark key.
    * @param aReadOnly Restrict OBJ bookmarks to reads.
    * @return None.
    */
   //--------------------------------------------------------------------------
   Folder(const char *aKey, bool aReadOnly) : mKey(aKey), mReadOnly(aReadOnly) {}
   Folder(const Folder &) = delete;
   Folder &operator=(const Folder &) = delete;

   //--------------------------------------------------------------------------
   /**
    * @brief End scoped access on shutdown.
    * @details No settings are modified at process exit.
    * @param None.
    * @return None.
    */
   //--------------------------------------------------------------------------
   ~Folder() { stop(); }

   //--------------------------------------------------------------------------
   /**
    * @brief Release the currently resolved URL.
    * @details A nil receiver is safe when no scope is active.
    * @param None.
    * @return None.
    */
   //--------------------------------------------------------------------------
   void stop()
   {
      [mUrl stopAccessingSecurityScopedResource];
      mUrl = nil;
   }

   //--------------------------------------------------------------------------
   /**
    * @brief Remove a saved grant.
    * @details Leave in-flight worker access valid until its normal release.
    * @param None.
    * @return None.
    */
   //--------------------------------------------------------------------------
   void forget() { QSettings().remove(QString::fromLatin1(mKey)); }

   //--------------------------------------------------------------------------
   /**
    * @brief Persist a folder explicitly selected by the user.
    * @details Apple supplies the bookmark data. Never accept it from a project.
    * @param aUrl Authorized directory.
    * @return True when the data was saved.
    */
   //--------------------------------------------------------------------------
   bool remember(NSURL *aUrl)
   {
      NSURLBookmarkCreationOptions tOptions = NSURLBookmarkCreationWithSecurityScope;
      if (mReadOnly)
      {
         tOptions |= NSURLBookmarkCreationSecurityScopeAllowOnlyReadAccess;
      }
      NSData *tData = [aUrl bookmarkDataWithOptions:tOptions includingResourceValuesForKeys:nil
                                     relativeToURL:nil error:nil];
      if (!tData)
      {
         return false;
      }
      QSettings tSettings;
      tSettings.setValue(QString::fromLatin1(mKey), QByteArray::fromNSData(tData));
      tSettings.sync();
      return tSettings.status() == QSettings::NoError;
   }

   //--------------------------------------------------------------------------
   /**
    * @brief Resume only an exact match for the required parent directory.
    * @details Refresh stale bookmarks and reject inaccessible or unrelated URLs.
    * @param aPath Absolute parent of the file chosen in the system panel.
    * @return True when the sandbox granted access.
    */
   //--------------------------------------------------------------------------
   bool restore(const QString &aPath)
   {
      stop();
      const QByteArray tData = QSettings().value(QString::fromLatin1(mKey)).toByteArray();
      if (tData.isEmpty())
      {
         return false;
      }
      BOOL tStale = NO;
      NSURL *tUrl = [NSURL URLByResolvingBookmarkData:tData.toNSData()
                        options:(NSURLBookmarkResolutionWithSecurityScope | NSURLBookmarkResolutionWithoutUI)
                        relativeToURL:nil bookmarkDataIsStale:&tStale error:nil];
      if (!tUrl || QString::fromNSString(tUrl.path) != aPath || ![tUrl startAccessingSecurityScopedResource])
      {
         return false;
      }
      mUrl = tUrl;
      if (tStale && !remember(tUrl))
      {
         forget();
      }
      return true;
   }

   //--------------------------------------------------------------------------
   /**
    * @brief Request the exact folder required for this operation.
    * @details Use the native directory panel. Declining persistent access still
    *          allows the system's current session grant to be used.
    * @param aOwner Dialog owner.
    * @param aPath Required absolute folder.
    * @return True when the user selected the requested folder.
    */
   //--------------------------------------------------------------------------
   bool request(QWidget *aOwner, const QString &aPath)
   {
      const QString tFolder = QFileDialog::getExistingDirectory(aOwner, "Choose the containing folder", aPath,
                                                                QFileDialog::ShowDirsOnly);
      if (tFolder.isEmpty())
      {
         return false;
      }
      if (QDir::cleanPath(tFolder) != aPath)
      {
         QMessageBox::warning(aOwner, "Folder access", "Choose this folder only:\n" + aPath);
         return false;
      }
      const QString tReason = mReadOnly ? "read OBJ materials and textures" : "save files atomically";
      if (QMessageBox::question(aOwner, "Remember folder?",
                                "Allow future access to " + aPath + " to " + tReason +
                                "? You can forget this permission in Help.",
                                QMessageBox::Yes | QMessageBox::No, QMessageBox::No) == QMessageBox::Yes)
      {
         if (!remember([NSURL fileURLWithPath:tFolder.toNSString() isDirectory:YES]))
         {
            QMessageBox::warning(aOwner, "Folder access", "Access could not be saved for future sessions.");
         }
      }
      return true;
   }
};

Folder tMaterials("store/objFolder", true);
Folder tOutput("store/outputFolder", false);

//------------------------------------------------------------------------------
/**
 * @brief Clear stored grants without interrupting a running save.
 * @details System panel permissions may remain until the process exits.
 * @param None.
 * @return None.
 */
//------------------------------------------------------------------------------
void forgetFolders()
{
   tMaterials.forget();
   tOutput.forget();
   QMessageBox::information(QApplication::activeWindow(), "Folder access",
                            "Saved folder access removed. Quit the app to end current session access.");
}

//------------------------------------------------------------------------------
/**
 * @brief Display the bundled privacy policy offline.
 * @details A local copy remains available without GitHub Pages or a connection.
 * @param None.
 * @return None.
 */
//------------------------------------------------------------------------------
void privacy()
{
   QDialog tDialog(QApplication::activeWindow());
   tDialog.setWindowTitle("Privacy policy");
   QVBoxLayout tLayout(&tDialog);
   QTextBrowser tPage;
   tPage.setOpenExternalLinks(true);
   tPage.setSource(QUrl::fromLocalFile(QCoreApplication::applicationDirPath() + "/../Resources/privacy.html"));
   tLayout.addWidget(&tPage);
   tDialog.resize(610, 480);
   tDialog.exec();
}
} // namespace

//------------------------------------------------------------------------------
/**
 * @brief Offer optional sibling access before starting an OBJ import.
 * @details Embedded vertex colors do not require a folder grant. The importer
 *          continues to enforce its own path and symlink boundary checks.
 * @param aOwner Dialog owner.
 * @param aFile Selected or dropped input.
 * @return False when a user cancels the operation.
 */
//------------------------------------------------------------------------------
bool prepareInput(QWidget *aOwner, const QString &aFile)
{
   tMaterials.stop();
   if (!aFile.endsWith(".obj", Qt::CaseInsensitive))
   {
      return true;
   }
   const QString tPath = QFileInfo(aFile).absolutePath();
   // Skip the extra dialog for small self-contained meshes. Never scan a
   // multi-gigabyte model on the GUI thread. A later mtllib is possible.
   QFile tInput(aFile);
   if (tInput.open(QIODevice::ReadOnly) && tInput.size() <= 65536)
   {
      const QRegularExpression tLibrary(QStringLiteral("(^|[\\r\\n])\\s*mtllib\\s"),
                                        QRegularExpression::CaseInsensitiveOption);
      if (!tLibrary.match(QString::fromUtf8(tInput.readAll())).hasMatch())
      {
         return true;
      }
   }
   tInput.close();
   if (tMaterials.restore(tPath))
   {
      return true;
   }
   const QMessageBox::StandardButton tChoice = QMessageBox::question(
      aOwner, "OBJ materials", "Does this OBJ need separate material or texture files?\n"
      "Choose Yes to allow its folder. Choose No to read the OBJ without requesting folder access.",
      QMessageBox::Yes | QMessageBox::No | QMessageBox::Cancel, QMessageBox::No);
   return tChoice == QMessageBox::No || (tChoice == QMessageBox::Yes && tMaterials.request(aOwner, tPath));
}

//------------------------------------------------------------------------------
/**
 * @brief Preserve QSaveFile's temporary-file and atomic replacement guarantees.
 * @details Test sibling creation with an auto-removed file. If the panel granted
 *          only one URL, request access to the exact output directory.
 * @param aOwner Dialog owner.
 * @param aFile Selected output.
 * @return True when saving can proceed.
 */
//------------------------------------------------------------------------------
bool prepareOutput(QWidget *aOwner, const QString &aFile)
{
   const QString tPath = QFileInfo(aFile).absolutePath();
   QTemporaryFile tProbe(QDir(tPath).filePath(".mapper-XXXXXX"));
   if (tProbe.open() || tOutput.restore(tPath))
   {
      return true;
   }
   if (QMessageBox::question(aOwner, "Save safely",
       "Allow access to the destination folder to create a temporary file beside your output?",
       QMessageBox::Yes | QMessageBox::Cancel, QMessageBox::Cancel) != QMessageBox::Yes)
   {
      return false;
   }
   return tOutput.request(aOwner, tPath);
}

//------------------------------------------------------------------------------
/**
 * @brief Release the saved output grant.
 * @details Called after the writer has closed its temporary file.
 * @param None.
 * @return None.
 */
//------------------------------------------------------------------------------
void finishOutput() { tOutput.stop(); }

//------------------------------------------------------------------------------
/**
 * @brief Add sandbox controls to the existing Help menu.
 * @details Keep these actions out of the GitHub distribution.
 * @param aOwner Window that owns the connections.
 * @param aMenu Application Help menu.
 * @return None.
 */
//------------------------------------------------------------------------------
void addHelp(QWidget *aOwner, QMenu *aMenu)
{
   QObject::connect(aMenu->addAction("Privacy policy"), &QAction::triggered, aOwner, &privacy);
   QObject::connect(aMenu->addAction("Forget saved folder access"), &QAction::triggered, aOwner, &forgetFolders);
}
}
}
// UNCLASSIFIED
