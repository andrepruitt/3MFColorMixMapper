// UNCLASSIFIED
// Copyright (c) 2026 Salt City Software
/** @file Preferences.cpp */

#include "Preferences.hpp"

namespace ColorMapper
{
/** Copy preferences once without overwriting newer settings or deleting old ones. */
void migrateSettings()
{
   QSettings tCurrent(QSettings::defaultFormat(), QSettings::UserScope, "Salt City Software", MAPPER_APP_NAME);
   tCurrent.setFallbacksEnabled(false);
   if (tCurrent.contains("migration/settingsV1"))
   {
      return;
   }
   QSettings tPrevious(QSettings::defaultFormat(), QSettings::UserScope, "PrusaTools", "CoreOneIndx8ColorMapper");
   tPrevious.setFallbacksEnabled(false);
   for (const QString &tKey : tPrevious.allKeys())
   {
      if (!tCurrent.contains(tKey))
      {
         tCurrent.setValue(tKey, tPrevious.value(tKey));
      }
   }
   tCurrent.sync();
   if (tCurrent.status() == QSettings::NoError)
   {
      tCurrent.setValue("migration/settingsV1", true);
   }
}
} // namespace ColorMapper

// UNCLASSIFIED
