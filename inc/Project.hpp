// UNCLASSIFIED
// Copyright (c) 2026 Salt City Software
/** @file Project.hpp */

#ifndef COLORMAPPER_PROJECT_HPP
#define COLORMAPPER_PROJECT_HPP

#include "Scene.hpp"
#include <QColor>
#include <QMap>
#include <QJsonArray>
#include <QJsonObject>
#include <QSet>
#include <QString>
#include <QStringList>

namespace ColorMapper
{
using Palette = QMap<int, QColor>;
using Mapping = QMap<int, int>;
using OpticalWeights = QMap<int, double>;

/** Nominal project height and optional per-filament optical hints. */
struct FilamentOptics
{
   double mHeight = 0;
   Palette mColors;
   QMap<int, double> mOpacity, mDistance;
   /** Read one optional INI setting, preserving empty slot positions. */
   void read(const QString &aKey, const QString &aValue);
   /** Estimate relative contributions of the active physical spools. */
   OpticalWeights weights(const Palette &aRack, const QJsonObject &aDetails = QJsonObject()) const;
};

/** One-based PrusaSlicer tool numbers. Unknown colors are invalid QColors.
 * Public operations throw std::runtime_error on invalid input or I/O errors. */
struct Project
{
   enum
   {
      MaxTools = 36,
      MaxDestinations = 255
   };
   enum Format
   {
      Prusa,
      Studio,
      Standard,
      Cura
   };
   Format mFormat = Prusa;
   QString mFormatName = "PrusaSlicer";
   bool mVertexColors = false;
   QSet<int> mUsed;
   Scene mScene;
   FilamentOptics mOptics;
   OpticalWeights mOutputWeights;
   Palette mColors; // Resolved author colors, including unused entries and virtual tools.
   Palette mExtruderColors, mFilamentColors;
   Palette mSuggestedColors; // Editable starting values, never reported as file colors.
                             /**
                              * @return Palette used to display the loaded project.
                              */
   Palette previewColors() const;
   QSet<int> mObjectTools, mVolumeTools, mFeatureTools, mPaintTools, mMixInputs;
   QJsonArray mMixes;
   QString mPrinterId, mPrinterModel, mPrinterVariant;
   QString mOutputTarget; // Empty preserves the original printer.
   QString mPath;
   QByteArray mDigest;
   QMap<int, QString> mPlates;          // Actual plate IDs, with names and instance counts.
   QMap<int, QStringList> mPlateImages; // Candidate archive members, never filesystem paths.
   QMap<int, int> mPlateCounts;
   QMap<int, QString> mPlateNames;
   int mPlate = 0;
   bool mMultiplePlates = false;
   /**
    * @return True when an occupied build plate must be selected.
    */
   bool needsPlate() const;
   // Shared by value with the worker. Populated when exporting another format to PrusaSlicer.
   QByteArray mConvertedModel, mConvertedParts;
   /**
    * @return True for a Studio-family project.
    */
   bool isStudio() const;
   /**
    * @return True if saving requires PrusaSlicer conversion.
    */
   bool needsConversion() const;
   // -1 requests a choice before reading meshes, 0 opens the first occupied plate.
   /**
    * @param aPath File path.
    * @param aProgress Optional progress receiver.
    * @param aPlate Build plate ID or selection mode.
    * @return Parsed project or plate inventory.
    */
   static Project load(const QString &aPath, LoadProgress *aProgress = nullptr, int aPlate = 0);
   /**
    * @return Output path derived from the source name with a mapped suffix.
    */
   QString suggestedName() const;
   /**
    * Write the mapped 3MF while retaining unrelated archive entries.
    * @param aOutput Destination archive path.
    * @param aMap Source-to-destination assignments.
    * @param aRack Physical slot colors.
    * @param aEdits Per-leaf overrides.
    * @param aProgress Optional progress receiver.
    * @param aMixes Ordered virtual tool recipes.
    */
   void save(const QString &aOutput, const Mapping &aMap, const Palette &aRack, const PartEdits &aEdits = PartEdits(),
             LoadProgress *aProgress = nullptr, const QJsonArray &aMixes = QJsonArray()) const;
   /**
    * @param aColor Filament RGB value.
    * @param aRack Physical slot colors.
    * @return Physical slot closest to the requested color.
    */
   static int nearestTool(const QColor &aColor, const Palette &aRack);
   /**
    * @param aSource Editable source colors.
    * @param aRack Physical slot colors.
    * @return Source-to-slot assignments minimizing color distance.
    */
   static Mapping match(const Palette &aSource, const Palette &aRack);
};
} // namespace ColorMapper

#endif // COLORMAPPER_PROJECT_HPP

// UNCLASSIFIED
