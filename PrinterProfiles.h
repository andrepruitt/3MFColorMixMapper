#pragma once
#include "PrinterTarget.h"
#include <QSettings>
#include <QVariant>

/** Stable preset keys are independent of display order and user profile names.
 * Count selectable inputs, including feeders sharing a nozzle. */
struct PrinterPreset
{
  const char *key;
  const char *label;
  int count;
  enum Shape { Custom, Toolchanger, OpenFrame, Feeder, Lite, Cabinet } shape;
};

inline const QList<PrinterPreset> &printerPresets()
{
  static const QList<PrinterPreset> tModels = {
      {"custom", "Custom printer", 0, PrinterPreset::Custom},
      {"indx4", "Prusa CORE One · INDX", 4, PrinterPreset::Toolchanger},
      {"indx8", "Prusa CORE One · INDX", 8, PrinterPreset::Toolchanger},
      {"mmu3", "Prusa MK4S · MMU3", 5, PrinterPreset::OpenFrame},
      {"xl2", "Prusa XL · 2 heads", 2, PrinterPreset::Toolchanger},
      {"xl5", "Prusa XL · 5 heads", 5, PrinterPreset::Toolchanger},
      {"coremmu", "Prusa CORE One · MMU3", 5, PrinterPreset::OpenFrame},
      {"mkmmu", "Prusa MK3S+ / MK4 · MMU3", 5, PrinterPreset::OpenFrame},
      {"mmu2s", "Prusa MK3S · MMU2S", 5, PrinterPreset::OpenFrame},
      {"corel4", "Prusa CORE One L · INDX", 4, PrinterPreset::Toolchanger},
      {"corel8", "Prusa CORE One L · INDX", 8, PrinterPreset::Toolchanger},
      {"lite", "Bambu A1 mini · AMS lite", 4, PrinterPreset::Lite},
      {"ams1", "Bambu Lab · AMS", 4, PrinterPreset::Feeder},
      {"ams2", "Bambu Lab · 2 × AMS", 8, PrinterPreset::Feeder},
      {"ams3", "Bambu Lab · 3 × AMS", 12, PrinterPreset::Feeder},
      {"ams4", "Bambu Lab · 4 × AMS", 16, PrinterPreset::Feeder},
      // The H3C routes expansion through tool 1, leaving eight direct inputs.
      {"h3c9", "Bambu Lab H3C · AMS H3", 9, PrinterPreset::Toolchanger},
      {"h3c12", "Bambu Lab H3C · 1 × AMS add-on", 12, PrinterPreset::Feeder},
      {"h3c16", "Bambu Lab H3C · 2 × AMS add-ons", 16, PrinterPreset::Feeder},
      {"h3c20", "Bambu Lab H3C · 3 × AMS add-ons", 20, PrinterPreset::Feeder},
      {"h3c24", "Bambu Lab H3C · expanded AMS", 24, PrinterPreset::Feeder},
      {"h2c5", "Bambu Lab H2C · AMS + spool", 5, PrinterPreset::Feeder},
      {"h2c7", "Bambu Lab H2C · Vortek", 7, PrinterPreset::Toolchanger},
      {"h2c24", "Bambu Lab H2C · expanded AMS", 24, PrinterPreset::Feeder},
      {"h2d2", "Bambu Lab H2D · dual", 2, PrinterPreset::Toolchanger},
      {"h2d5", "Bambu Lab H2D · AMS + spool", 5, PrinterPreset::Feeder},
      {"h2d8", "Bambu Lab H2D · 2 × AMS", 8, PrinterPreset::Feeder},
      {"h2d24", "Bambu Lab H2D · expanded AMS", 24, PrinterPreset::Feeder},
      {"h2s4", "Bambu Lab H2S · AMS 2 Pro", 4, PrinterPreset::Feeder},
      {"h2s24", "Bambu Lab H2S · expanded AMS", 24, PrinterPreset::Feeder},
      {"x2d2", "Bambu Lab X2D · dual", 2, PrinterPreset::Toolchanger},
      {"x2d5", "Bambu Lab X2D · AMS + spool", 5, PrinterPreset::Feeder},
      {"a1lite", "Bambu Lab A1 · AMS lite", 4, PrinterPreset::Lite},
      {"p2s", "Bambu Lab P2S · AMS 2 Pro", 4, PrinterPreset::Feeder},
      {"p1", "Bambu Lab P1P / P1S · AMS", 4, PrinterPreset::Feeder},
      {"x1", "Bambu Lab X1C / X1E · AMS", 4, PrinterPreset::Feeder},
      {"kobra3", "Anycubic Kobra 3 · ACE Pro", 4, PrinterPreset::Feeder},
      {"kobra3x", "Anycubic Kobra 3 · 2 × ACE Pro", 8, PrinterPreset::Feeder},
      {"kobra3max", "Anycubic Kobra 3 Max V2", 4, PrinterPreset::Feeder},
      {"kobra3max8", "Anycubic Kobra 3 Max V2", 8, PrinterPreset::Feeder},
      {"kx4", "Anycubic Kobra X · built-in", 4, PrinterPreset::OpenFrame},
      {"kx7", "Anycubic Kobra X · ACE 2 Pro", 7, PrinterPreset::Feeder},
      {"kx11", "Anycubic Kobra X · 2 × ACE 2 Pro", 11, PrinterPreset::Feeder},
      {"kx15", "Anycubic Kobra X · 3 × ACE 2 Pro", 15, PrinterPreset::Feeder},
      {"kx19", "Anycubic Kobra X · 4 × ACE 2 Pro", 19, PrinterPreset::Feeder},
      {"s1_4", "Anycubic Kobra S1 · ACE 2 Pro", 4, PrinterPreset::Feeder},
      {"s1_8", "Anycubic Kobra S1 · 2 × ACE 2 Pro", 8, PrinterPreset::Feeder},
      {"s1_12", "Anycubic Kobra S1 · 3 × ACE 2 Pro", 12, PrinterPreset::Feeder},
      {"s1_16", "Anycubic Kobra S1 · 4 × ACE 2 Pro", 16, PrinterPreset::Feeder},
      {"s1max_4", "Anycubic Kobra S1 Max · ACE 2 Pro", 4, PrinterPreset::Feeder},
      {"s1max_8", "Anycubic Kobra S1 Max · 2 × ACE 2 Pro", 8, PrinterPreset::Feeder},
      {"s1max_12", "Anycubic Kobra S1 Max · 3 × ACE 2 Pro", 12, PrinterPreset::Feeder},
      {"s1max_16", "Anycubic Kobra S1 Max · 4 × ACE 2 Pro", 16, PrinterPreset::Feeder},
      {"cfs1", "Creality K2 · CFS", 4, PrinterPreset::Cabinet},
      {"cfs4", "Creality K2 · 4 × CFS", 16, PrinterPreset::Cabinet},
      {"k3", "Creality K3 · KliTek", 4, PrinterPreset::Toolchanger},
      {"k1", "Creality K1 · CFS-C", 4, PrinterPreset::Cabinet},
      {"cfs2", "Creality K2 · 2 × CFS", 8, PrinterPreset::Cabinet},
      {"cfs3", "Creality K2 · 3 × CFS", 12, PrinterPreset::Cabinet},
      {"sparkx", "Creality SPARKX i7 · CFS Lite", 4, PrinterPreset::Lite},
      {"sermoon", "Creality Sermoon D3 Pro", 2, PrinterPreset::Toolchanger},
      {"hi_4", "Creality Hi · CFS", 4, PrinterPreset::Cabinet},
      {"hi_8", "Creality Hi · 2 × CFS", 8, PrinterPreset::Cabinet},
      {"hi_12", "Creality Hi · 3 × CFS", 12, PrinterPreset::Cabinet},
      {"hi_16", "Creality Hi · 4 × CFS", 16, PrinterPreset::Cabinet},
      {"qidi_4", "QIDI Q2 / Plus4 / Max4 · Box", 4, PrinterPreset::Cabinet},
      {"qidi_8", "QIDI Q2 / Plus4 / Max4 · 2 × Box", 8, PrinterPreset::Cabinet},
      {"qidi_12", "QIDI Q2 / Plus4 / Max4 · 3 × Box", 12, PrinterPreset::Cabinet},
      {"qidi_16", "QIDI Q2 / Plus4 / Max4 · 4 × Box", 16, PrinterPreset::Cabinet},
      {"u1", "Snapmaker U1 · SnapSwap", 4, PrinterPreset::Toolchanger},
      {"j1", "Snapmaker J1 / J1s · IDEX", 2, PrinterPreset::Toolchanger},
      {"canvas", "ELEGOO Centauri Carbon 2 · CANVAS", 4, PrinterPreset::Lite},
      {"canvas2", "ELEGOO Centauri 2 · CANVAS", 4, PrinterPreset::Lite},
      {"ad5x", "Flashforge AD5X · IFS", 4, PrinterPreset::Cabinet},
      {"creator3", "Flashforge Creator 3 Pro", 2, PrinterPreset::Toolchanger},
      {"atom_6", "AtomForm Palette 300 · RFD-6", 6, PrinterPreset::Cabinet},
      {"atom_12", "AtomForm Palette 300 · 2 × RFD-6", 12, PrinterPreset::Cabinet},
      {"atom_18", "AtomForm Palette 300 · 3 × RFD-6", 18, PrinterPreset::Cabinet},
      {"atom_24", "AtomForm Palette 300 · 4 × RFD-6", 24, PrinterPreset::Cabinet},
      {"atom_30", "AtomForm Palette 300 · 5 × RFD-6", 30, PrinterPreset::Cabinet},
      {"atom_36", "AtomForm Palette 300 · 6 × RFD-6", 36, PrinterPreset::Cabinet},
      {"um", "UltiMaker S3 / S5 / S7", 2, PrinterPreset::Toolchanger},
      {"raise", "Raise3D E2 / Pro3", 2, PrinterPreset::Toolchanger},
      {"marathon", "Formbot Marathon · IDEX", 2, PrinterPreset::Toolchanger},
      {"palette3", "Mosaic Palette 3", 4, PrinterPreset::Feeder},
      {"palette3pro", "Mosaic Palette 3 Pro", 8, PrinterPreset::Feeder},
      {"palettex", "Mosaic Palette X", 8, PrinterPreset::Feeder},
      {"kcm4", "Co Print KCM", 4, PrinterPreset::Feeder},
      {"kcm8", "Co Print KCM", 8, PrinterPreset::Feeder},
      {"voron6", "Voron Trident / 2.4 · INDX", 6, PrinterPreset::Toolchanger},
      {"ercf_4", "ERCF v2 · 4 gates", 4, PrinterPreset::Feeder},
      {"ercf_8", "ERCF v2 · 8 gates", 8, PrinterPreset::Feeder},
      {"ercf_12", "ERCF v2 · 12 gates", 12, PrinterPreset::Feeder},
      {"boxturtle", "Armored Turtle · BoxTurtle", 4, PrinterPreset::Feeder}
  };
  return tModels;
}

struct PrinterProfile
{
  QString name;
  QString preset;
  int count;
  Palette colors; // Retain hidden slots separately on each printer.

  // The catalog ID identifies both the machine and its exact nozzle variant.
  // Empty means to follow the printer embedded in each incoming project.
  QString targetId;

  bool operator==(const PrinterProfile &aOther) const
  {
    return name == aOther.name && preset == aOther.preset &&
           count == aOther.count && colors == aOther.colors && targetId == aOther.targetId;
  }

  Palette rack() const
  {
    Palette tActive;
    for (int i = 1; i <= count; ++i)
      tActive[i] = colors.value(i);
    return tActive;
  }
};

/** One settings value keeps the selected printer and its records together.
 * Names are data, never paths or settings keys. */
struct PrinterProfiles
{
  QList<PrinterProfile> printers;
  int active = 0;

  QString outputTarget() const
  {
    return printers.at(active).targetId;
  }

  bool operator==(const PrinterProfiles &aOther) const
  {
    return active == aOther.active && printers == aOther.printers;
  }

  bool contains(const QString &aName, int aSkip = -1) const
  {
    for (int i = 0; i < printers.size(); ++i)
      if (i != aSkip && printers.at(i).name.compare(aName, Qt::CaseInsensitive) == 0)
        return true;
    return false;
  }

  QVariantMap toVariantMap() const
  {
    QVariantList tItems;
    for (const PrinterProfile &tProfile : printers)
    {
      QStringList tColors;
      for (int i = 1; i <= Project::MaxTools; ++i)
        tColors.append(tProfile.colors.value(i).name());
      QVariantMap tItem;
      tItem["name"] = tProfile.name;
      tItem["model"] = tProfile.preset;
      tItem["count"] = tProfile.count;
      tItem["targetId"] = tProfile.targetId;
      tItem["colors"] = tColors;
      tItems.append(tItem);
    }
    QVariantMap tData;
    tData["printers"] = tItems;
    tData["active"] = active;
    return tData;
  }

  bool save(QSettings &aSettings) const
  {
    aSettings.setValue("printer/profilesV1", toVariantMap());
    aSettings.sync();
    return aSettings.status() == QSettings::NoError;
  }

  void load(QSettings &aSettings, const Palette &aDefaults)
  {
    printers.clear();
    active = 0;
    const QVariantMap tData = aSettings.value("printer/profilesV1").toMap();
    const QVariantList tItems = tData.value("printers").toList();
    for (int i = 0; i < tItems.size(); ++i)
    {
      const QVariantMap tItem = tItems.at(i).toMap();
      PrinterProfile tEntry{tItem.value("name").toString().trimmed(), "custom",
                            tItem.value("count").toInt(), aDefaults, QString()};
      if (tEntry.name.isEmpty() || contains(tEntry.name) ||
          tEntry.count < 1 || tEntry.count > Project::MaxTools)
        continue;
      for (const PrinterPreset &tPreset : printerPresets())
        if (tItem.value("model").toString() == tPreset.key && tPreset.count == tEntry.count)
          tEntry.preset = tPreset.key;
      const QString tId = tItem.value("targetId").toString();
      if (!tId.isEmpty() && PrinterTarget::count(tId) == tEntry.count)
        tEntry.targetId = tId;
      const QStringList tColors = tItem.value("colors").toStringList();
      for (int j = 0; j < tColors.size() && j < Project::MaxTools; ++j)
      {
        const QColor tColor(tColors.at(j));
        if (tColor.isValid())
          tEntry.colors[j+1] = tColor;
      }
      if (i == tData.value("active").toInt())
        active = printers.size();
      printers.append(tEntry);
    }
    if (printers.isEmpty())
    {
      // Import the single rack from the Colors release on first launch.
      int tCount = aSettings.value("printer/toolCount", 8).toInt();
      if (tCount < 1 || tCount > Project::MaxTools)
        tCount = 8;
      PrinterProfile tLegacy{"My printer", "custom", tCount, aDefaults, QString()};
      for (int i = 1; i <= Project::MaxTools; ++i)
      {
        QColor tColor(aSettings.value(QString("printer_tool_%1").arg(i)).toString());
        if (tColor.isValid())
          tLegacy.colors[i] = tColor;
      }
      printers.append(tLegacy);
    }
  }
};
