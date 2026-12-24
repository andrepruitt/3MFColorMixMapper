// UNCLASSIFIED
// Copyright (c) 2026 Salt City Software
/** @file Preferences.hpp */

#ifndef COLORMAPPER_PREFERENCES_HPP
#define COLORMAPPER_PREFERENCES_HPP

#include <QSettings>

namespace ColorMapper
{
//------------------------------------------------------------------------------
/**
 * @brief Copy previous preferences on first launch.
 */
//------------------------------------------------------------------------------
void migrateSettings();
} // namespace ColorMapper

#endif // COLORMAPPER_PREFERENCES_HPP

// UNCLASSIFIED
