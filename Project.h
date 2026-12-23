#pragma once
#include "Scene.h"
#include <QColor>
#include <QMap>
#include <QJsonArray>
#include <QSet>
#include <QString>
#include <QStringList>

using Palette = QMap<int, QColor>;
using Mapping = QMap<int, int>;

/** One-based PrusaSlicer tool numbers. Unknown colors are invalid QColors.
 * Public operations throw std::runtime_error on invalid input or I/O errors. */
struct Project
{
  enum { MaxTools = 36, MaxDestinations = 255 };
  enum Format { Prusa, Studio, Standard, Cura };
  Format format = Prusa;
  QString formatName = "PrusaSlicer";
  bool vertexColors = false;
  QSet<int> used;
  Scene scene;
  Palette colors; // Resolved author colors, including unused entries and virtual tools.
  Palette extruderColors, filamentColors;
  Palette suggestedColors; // Editable starting values, never reported as file colors.
  Palette previewColors() const;
  QSet<int> objectTools, volumeTools, featureTools, paintTools, mixInputs;
  QJsonArray mixes;
  QString printerId, printerModel, printerVariant;
  QString outputTarget; // Empty preserves the original printer.
  QString path;
  QByteArray digest;
  QMap<int, QString> plates; // Actual plate IDs, with names and instance counts.
  QMap<int, QStringList> plateImages; // Candidate archive members, never filesystem paths.
  QMap<int, int> plateCounts;
  QMap<int, QString> plateNames;
  int plate = 0;
  bool multiplePlates = false;
  bool needsPlate() const { return !plate && plates.size() > 1; }
  // Shared by value with the worker. Populated when exporting another format to PrusaSlicer.
  QByteArray convertedModel, convertedParts;
  bool isStudio() const { return format == Studio; }
  bool needsConversion() const { return !convertedModel.isEmpty(); }
  // -1 requests a choice before reading meshes, 0 opens the first occupied plate.
  static Project load(const QString &aPath, LoadProgress *aProgress = nullptr, int aPlate = 0);
  QString suggestedName() const;
  void save(const QString &aOutput, const Mapping &aMap, const Palette &aRack,
            const PartEdits &aEdits = PartEdits(), LoadProgress *aProgress = nullptr,
            const QJsonArray &aMixes = QJsonArray()) const;
  static int nearestTool(const QColor &aColor, const Palette &aRack);
  static Mapping match(const Palette &aSource, const Palette &aRack);
};
