// UNCLASSIFIED
// Copyright (c) 2026 Salt City Software
//------------------------------------------------------------------------------
/**
 * @file Preferences.hpp
 * @brief Declare the interface to migrate settings from earlier application names.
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

#ifndef COLORMAPPER_PREFERENCES_HPP
#define COLORMAPPER_PREFERENCES_HPP

#include <QSettings>

namespace ColorMapper
{
//------------------------------------------------------------------------------
/**
 * @brief Copy previous preferences on first launch.
 *
 * @details Only missing values should be recovered from a previous application identity.
 *
 * @param None.
 *
 * @return None.
 */
//------------------------------------------------------------------------------
void migrateSettings();
} // namespace ColorMapper

#endif // COLORMAPPER_PREFERENCES_HPP

// UNCLASSIFIED
