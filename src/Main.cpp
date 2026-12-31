// UNCLASSIFIED
// Copyright (c) 2026 Salt City Software
//------------------------------------------------------------------------------
/**
 * @file Main.cpp
 * @brief Start the desktop application.
 * @date 2026-12-25
 *
 * @details Settings migration precedes window construction so that the first layout and rack reflect
 *    the saved preferences.
 *
 * @param None. Inputs are documented on the individual functions.
 *
 * @return No file-level return value.
 */
//------------------------------------------------------------------------------

#include "MainWindow.hpp"
#include "Preferences.hpp"

//------------------------------------------------------------------------------
/**
 * @brief Open the application and optionally load the first file argument.
 *
 * @details Set the application identity before migration and initialize the window before processing
 *    an optional command-line path.
 *
 * @param aArgumentCount Number of command-line arguments.
 * @param aArguments Argument vector supplied by the operating system.
 *
 * @return Qt event loop exit status.
 */
//------------------------------------------------------------------------------
int main(int aArgumentCount, char *aArguments[])
{
#ifdef Q_OS_LINUX
   // Ask the session portal for the desktop's file chooser. Respect explicit
   // platform themes and leave headless test processes independent of D-Bus.
   if (qEnvironmentVariableIsEmpty("QT_QPA_PLATFORMTHEME") &&
       !qEnvironmentVariableIsEmpty("DBUS_SESSION_BUS_ADDRESS") &&
       qgetenv("QT_QPA_PLATFORM") != "offscreen")
   {
      qputenv("QT_QPA_PLATFORMTHEME", "xdgdesktopportal");
   }
#endif
   QApplication tApp(aArgumentCount, aArguments);
   QApplication::setApplicationName(QStringLiteral(MAPPER_APP_NAME));
   QApplication::setApplicationDisplayName(QStringLiteral(MAPPER_APP_NAME));
   QApplication::setWindowIcon(QIcon(QStringLiteral(":/studio/Mapper.png")));
#ifdef Q_OS_LINUX
   QApplication::setDesktopFileName(QStringLiteral(MAPPER_APP_NAME));
#endif
   QApplication::setOrganizationName("Salt City Software");
#ifdef MAPPER_STORE
   // Keep preferences and security bookmarks inside the app container.
   QSettings::setDefaultFormat(QSettings::IniFormat);
#endif
   ColorMapper::migrateSettings();
   QApplication::setApplicationVersion(QStringLiteral(MAPPER_VERSION));
   ColorMapper::MainWindow tWindow;
   tWindow.show();
   if (tApp.arguments().size() > 1)
   {
      tWindow.openProject(tApp.arguments().at(1));
   }
   return tApp.exec();
}

// UNCLASSIFIED
