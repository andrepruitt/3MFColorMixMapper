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

/**
 * @return Available printer families and nominal slot counts.
 */
const QList<PrinterPreset> &printerPresets();

/** One settings value keeps the selected printer and its records together.
 * Names are data, never paths or settings keys. */
struct PrinterProfiles
{
   QList<PrinterProfile> mPrinters;
   int mActive = 0;

   /**
    * @return Selected export preset ID.
    */
   QString outputTarget() const;

   /**
    * @param aOther Value to compare.
    * @return True when all persisted values agree.
    */
   bool operator==(const PrinterProfiles &aOther) const;

   /**
    * @param aName Printer name or preset ID.
    * @param aSkip Profile index excluded from the search.
    * @return True if another printer already uses the requested name.
    */
   bool contains(const QString &aName, int aSkip = -1) const;

   /**
    * @return Settings representation of the profile collection.
    */
   QVariantMap toVariantMap() const;

   /**
    * @param aSettings Application settings store.
    * @return True if profile settings were saved.
    */
   bool save(QSettings &aSettings) const;

   /**
    * Restore profiles with defaults for missing tools.
    * @param aSettings Application settings store.
    * @param aDefaults Initial physical tool colors.
    */
   void load(QSettings &aSettings, const Palette &aDefaults);
};
} // namespace ColorMapper

#endif // COLORMAPPER_PRINTERPROFILES_HPP

// UNCLASSIFIED
