// UNCLASSIFIED
// Copyright (c) 2026 Salt City Software
//------------------------------------------------------------------------------
/**
 * @file PrinterProfiles.hpp
 * @brief Declare the interface to persist and restore the printer collection.
 * @date 2026-12-25
 *
 * @details Each profile includes its target, nozzle selection, tower preference and filament records.
 *    Older stores may contain only a single rack.
 *
 * @param None. Inputs are documented on the individual functions.
 *
 * @return No file-level return value.
 */
//------------------------------------------------------------------------------

#ifndef COLORMAPPER_PRINTERPROFILES_HPP
#define COLORMAPPER_PRINTERPROFILES_HPP

#include "PrinterProfile.hpp"
#include "PrinterTarget.hpp"
#include <QSettings>
#include <QVariant>

namespace ColorMapper
{
//------------------------------------------------------------------------------
/**
 * @brief Stable preset keys are independent of display order and user profile names.
 *
 * @details Count selectable inputs, including feeders sharing a nozzle.
 *
 * @param None.
 *
 * @return Not applicable to a type declaration.
 */
//------------------------------------------------------------------------------
struct PrinterPreset
{
   const char *mKey;
   const char *mLabel;
   int mCount;
   enum Shape
   {
      Custom,
      Toolchanger,
      OpenFrame,
      Feeder,
      Lite,
      Cabinet
   } mShape;
};

//------------------------------------------------------------------------------
/**
 * @brief Enumerate the supported printer families for the setup dialog.
 *
 * @details The stable preset key survives display-name changes and groups related printer variants.
 *
 * @param None.
 *
 * @return Available printer families and nominal slot counts.
 */
//------------------------------------------------------------------------------
const QList<PrinterPreset> &printerPresets();

//------------------------------------------------------------------------------
/**
 * @brief One settings value keeps the selected printer and its records together.
 *
 * @details Names are data, never paths or settings keys.
 *
 * @param None.
 *
 * @return Not applicable to a type declaration.
 */
//------------------------------------------------------------------------------
struct PrinterProfiles
{
   QList<PrinterProfile> mPrinters;
   int mActive = 0;

   //------------------------------------------------------------------------------
   /**
    * @brief Resolve the export preset stored with the active printer.
    *
    * @details An empty result instructs the export path to retain the input printer.
    *
    * @param None.
    *
    * @return Selected export preset ID.
    */
   //------------------------------------------------------------------------------
   QString outputTarget() const;

   //------------------------------------------------------------------------------
   /**
    * @brief Compare persisted settings to detect changes before recording an edit.
    *
    * @details Changing only the selected printer is still a configuration change.
    *
    * @param aOther Value to compare.
    *
    * @return True when all persisted values agree.
    */
   //------------------------------------------------------------------------------
   bool operator==(const PrinterProfiles &aOther) const;

   //------------------------------------------------------------------------------
   /**
    * @brief Check for a conflicting profile name while optionally excluding the current entry.
    *
    * @details A rename can exclude its current record while checking the other names.
    *
    * @param aName Printer name or preset ID.
    * @param aSkip Profile index excluded from the search.
    *
    * @return True if another printer already uses the requested name.
    */
   //------------------------------------------------------------------------------
   bool contains(const QString &aName, int aSkip = -1) const;

   //------------------------------------------------------------------------------
   /**
    * @brief Serialize the printer collection and active index for QSettings.
    *
    * @details Use the same field names for local preferences and portable profile exports.
    *
    * @param None.
    *
    * @return Settings representation of the profile collection.
    */
   //------------------------------------------------------------------------------
   QVariantMap toVariantMap() const;

   //------------------------------------------------------------------------------
   /**
    * @brief Persist the collection and flush pending settings to storage.
    *
    * @details Flush the settings before reporting success to the window.
    *
    * @param aSettings Application settings store.
    *
    * @return True if profile settings were saved.
    */
   //------------------------------------------------------------------------------
   bool save(QSettings &aSettings) const;

   //------------------------------------------------------------------------------
   /**
    * @brief Restore valid profiles and migrate the legacy rack if none survive validation.
    *
    * @details Validate restored data before using the legacy rack as a fallback.
    *
    * @param aSettings Application settings store.
    * @param aDefaults Initial physical tool colors.
    *
    * @return None.
    */
   //------------------------------------------------------------------------------
   void load(QSettings &aSettings, const Palette &aDefaults);
};
} // namespace ColorMapper

#endif // COLORMAPPER_PRINTERPROFILES_HPP

// UNCLASSIFIED
