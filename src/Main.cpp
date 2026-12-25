// UNCLASSIFIED
// Copyright (c) 2026 Salt City Software
/** @file Main.cpp */

#include "MainWindow.hpp"
#include "Preferences.hpp"

//------------------------------------------------------------------------------
/**
 * @brief Open the application and optionally load the first file argument.
 *
 * @param aArgumentCount Number of command-line arguments.
 * @param aArguments Argument vector supplied by the operating system.
 * @return Qt event loop exit status.
 */
//------------------------------------------------------------------------------
int main(int aArgumentCount, char *aArguments[])
{
   QApplication tApp(aArgumentCount, aArguments);
   QApplication::setApplicationName(QStringLiteral(MAPPER_APP_NAME));
   QApplication::setApplicationDisplayName(QStringLiteral(MAPPER_APP_NAME));
   QApplication::setWindowIcon(QIcon(QStringLiteral(":/studio/Mapper.png")));
#ifdef Q_OS_LINUX
   QApplication::setDesktopFileName(QStringLiteral(MAPPER_APP_NAME));
#endif
   QApplication::setOrganizationName("Salt City Software");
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
