// UNCLASSIFIED
// Copyright (c) 2026 Salt City Software
/** @file PrinterProfiles.hpp */

#ifndef COLORMAPPER_PRINTERPROFILES_HPP
#define COLORMAPPER_PRINTERPROFILES_HPP

#include "PrinterProfile.hpp"
#include "PrinterTarget.hpp"
#include <QSettings>
#include <QVariant>

namespace ColorMapper
{
/** Stable preset keys are independent of display order and user profile names.
 * Count selectable inputs, including feeders sharing a nozzle. */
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
 * @return Available printer families and nominal slot counts.
 */
//------------------------------------------------------------------------------
const QList<PrinterPreset> &printerPresets();

/** One settings value keeps the selected printer and its records together.
 * Names are data, never paths or settings keys. */
struct PrinterProfiles
{
   QList<PrinterProfile> mPrinters;
   int mActive = 0;

   //------------------------------------------------------------------------------
   /**
    * @brief Resolve the export preset stored with the active printer.
    *
    * @return Selected export preset ID.
    */
   //------------------------------------------------------------------------------
   QString outputTarget() const;

   //------------------------------------------------------------------------------
   /**
    * @brief Compare persisted settings to detect changes before recording an edit.
    *
    * @param aOther Value to compare.
    * @return True when all persisted values agree.
    */
   //------------------------------------------------------------------------------
   bool operator==(const PrinterProfiles &aOther) const;

   //------------------------------------------------------------------------------
   /**
    * @brief Check for a conflicting profile name while optionally excluding the current entry.
    *
    * @param aName Printer name or preset ID.
    * @param aSkip Profile index excluded from the search.
    * @return True if another printer already uses the requested name.
    */
   //------------------------------------------------------------------------------
   bool contains(const QString &aName, int aSkip = -1) const;

   //------------------------------------------------------------------------------
   /**
    * @brief Serialize the printer collection and active index for QSettings.
    *
    * @return Settings representation of the profile collection.
    */
   //------------------------------------------------------------------------------
   QVariantMap toVariantMap() const;

   //------------------------------------------------------------------------------
   /**
    * @brief Persist the collection and flush pending settings to storage.
    *
    * @param aSettings Application settings store.
    * @return True if profile settings were saved.
    */
   //------------------------------------------------------------------------------
   bool save(QSettings &aSettings) const;

   //------------------------------------------------------------------------------
   /**
    * @brief Restore valid profiles and migrate the legacy rack if none survive validation.
    *
    * @param aSettings Application settings store.
    * @param aDefaults Initial physical tool colors.
    */
   //------------------------------------------------------------------------------
   void load(QSettings &aSettings, const Palette &aDefaults);
};
} // namespace ColorMapper

#endif // COLORMAPPER_PRINTERPROFILES_HPP

// UNCLASSIFIED
