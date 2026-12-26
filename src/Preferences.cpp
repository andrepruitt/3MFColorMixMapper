// UNCLASSIFIED
// Copyright (c) 2026 Salt City Software
//------------------------------------------------------------------------------
/**
 * @file Preferences.cpp
 * @brief Migrate settings from earlier application names.
 * @date 2026-12-25
 *
 * @details Preserve values already written by the current application when looking for settings under
 *    the legacy organization.
 *
 * @param None. Inputs are documented on the individual functions.
 *
 * @return No file-level return value.
 */
//------------------------------------------------------------------------------

#include "Preferences.hpp"

namespace ColorMapper
{
//------------------------------------------------------------------------------
/**
 * @brief Copy preferences once without overwriting newer settings or deleting old ones.
 *
 * @details Only missing values should be recovered from a previous application identity.
 *
 * @param None.
 *
 * @return None.
 */
//------------------------------------------------------------------------------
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
