#pragma once
#include "Project.h"
#include <QJsonDocument>
#include <QJsonObject>
#include <stdexcept>

/** Recipes retain source IDs on import. Destination IDs follow the physical rack. */
namespace ColorMix
{
inline bool gradient(const QJsonObject &aMix)
{
  return aMix.value("kind") == "gradient";
}

inline int indexOf(const QJsonArray &aMixes, int aSource)
{
  int tIndex = -1;
  for (int i = 0; i < aMixes.size() && tIndex < 0; ++i)
    if (aMixes.at(i).toObject().value("id").toInt() == aSource)
      tIndex = i;
  return tIndex;
}

/** Validate both editor output and untrusted archive recipes before use. */
inline bool valid(const QJsonArray &aMixes, int aCount)
{
  if (aCount + aMixes.size() > Project::MaxDestinations)
    return false;
  for (const QJsonValue &tValue : aMixes)
  {
    const QJsonObject tMix = tValue.toObject();
    const bool tGradient = gradient(tMix);
    const QJsonArray tParts = tMix.value("components").toArray();
    if (tParts.size() < 2 || (!tGradient && (tParts.size() > 3 ||
        tMix.value("kind").toString("fullspectrum") != "fullspectrum")))
      return false;
    if ((tMix.contains("minz") && !tMix.value("minz").isDouble()) ||
        (tMix.contains("maxz") && !tMix.value("maxz").isDouble()))
      return false;
    if (tMix.contains("minz") && tMix.contains("maxz") &&
        tMix.value("minz").toDouble() >= tMix.value("maxz").toDouble())
      return false;
    double tLast = -1;
    QSet<int> tSeen;
    for (const QJsonValue &tPart : tParts)
    {
      const QJsonObject tComponent = tPart.toObject();
      const int tId = tComponent.value("extruder").toInt();
      const double tWeight = tComponent.value(tGradient ? "position" : "ratio").toDouble(-1);
      if (tId < 1 || tId > aCount || tComponent.contains(tGradient ? "ratio" : "position") ||
          (tGradient ? (tWeight < 0 || tWeight > 1 || tWeight <= tLast)
                     : (tWeight <= 0 || tWeight > 100 || tSeen.contains(tId))))
        return false;
      tSeen.insert(tId);
      tLast = tWeight;
    }
    if (tSeen.size() < 2)
      return false;
  }
  return true;
}

/** Predict the displayed color with the same model used to search recipes. */
QColor preview(const QJsonObject &aMix, const Palette &aRack);

enum class Mode { Physical, Needed, All };

/** Build a complete plan before changing the preview or undo stack. */
struct Plan
{
  Mapping map;
  QJsonArray mixes;
  PartEdits edits;
};
Plan match(const Project &aProject, const Palette &aSource, const Palette &aRack,
           const QJsonArray &aCurrent, const PartEdits &aEdits, Mode aMode);

/** Fit imported blends to physical spools, retaining their source IDs and order. */
QJsonArray fit(const Project &aProject, const Palette &aSource, const Palette &aRack,
               const QJsonArray &aCurrent);

inline Palette destinations(Palette aRack, const QJsonArray &aMixes)
{
  for (const QJsonValue &tValue : aMixes)
  {
    const QColor tColor = preview(tValue.toObject(),aRack);
    aRack.insert(aRack.size()+1,tColor);
  }
  return aRack;
}

/** Build PrusaSlicer FullSpectrum v1 metadata with absolute one-based IDs. */
inline QJsonObject encode(const Palette &aRack, const QJsonArray &aMixes)
{
  QJsonArray tPhysical, tVirtual;
  for (int i = 1; i <= aRack.size(); ++i)
    tPhysical.append(QJsonObject{{"id",i},{"color",aRack.value(i).name().toUpper()}});
  for (const QJsonValue &tValue : aMixes)
  {
    QJsonObject tMix = tValue.toObject();
    tMix["id"] = int(aRack.size()+tVirtual.size()+1);
    QString tColor = preview(tMix,aRack).name().toUpper();
    if (gradient(tMix))
    {
      tColor = "g";
      for (const QJsonValue &tPart : tMix.value("components").toArray())
      {
        const QJsonObject tStop = tPart.toObject();
        tColor += ":" + aRack.value(tStop.value("extruder").toInt()).name().toUpper() +
                  "," + QString::number(tStop.value("position").toDouble(),'g',15);
      }
    }
    tMix["color"] = tColor;
    tVirtual.append(tMix);
  }
  return QJsonObject{{"version",1},{"physical_extruders",tPhysical},{"virtual_extruders",tVirtual}};
}

inline void decode(Project &aProject, const QByteArray &aBytes)
{
  const QJsonObject tRoot = QJsonDocument::fromJson(aBytes).object();
  const QJsonArray tPhysical = tRoot.value("physical_extruders").toArray();
  const QJsonArray tVirtual = tRoot.value("virtual_extruders").toArray();
  if (tRoot.value("version").toInt() != 1 || tPhysical.isEmpty() ||
      !tRoot.value("virtual_extruders").isArray() || !valid(tVirtual,tPhysical.size()))
    throw std::runtime_error("Unsupported or invalid Prusa ColorMix recipes.");
  Palette tRack;
  for (const QJsonValue &tValue : tPhysical)
  {
    const int tId = tValue.toObject().value("id").toInt();
    if (tId < 1 || tId > tPhysical.size() || tRack.contains(tId))
      throw std::runtime_error("Invalid ColorMix physical tool ID.");
    QColor tColor(tValue.toObject().value("color").toString());
    tRack[tId] = tColor.isValid() ? tColor : aProject.colors.value(tId);
    if (!aProject.colors.value(tId).isValid())
      aProject.colors[tId] = tRack.value(tId);
  }
  for (const QJsonValue &tValue : tVirtual)
  {
    const QJsonObject tMix = tValue.toObject();
    const int tId = tMix.value("id").toInt();
    if (tId <= tRack.size() || tId > Project::MaxDestinations || indexOf(aProject.mixes,tId) >= 0)
      throw std::runtime_error("Invalid or duplicate ColorMix virtual tool ID.");
    QColor tColor(tMix.value("color").toString());
    aProject.colors[tId] = tColor.isValid() ? tColor : preview(tMix,tRack);
    for (const QJsonValue &tPart : tMix.value("components").toArray())
      aProject.mixInputs.insert(tPart.toObject().value("extruder").toInt());
    aProject.mixes.append(tMix);
  }
}
}
