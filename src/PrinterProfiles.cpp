// UNCLASSIFIED
// Copyright (c) 2026 Salt City Software
//------------------------------------------------------------------------------
/**
 * @file PrinterProfiles.cpp
 * @brief Persist and restore the printer collection.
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

#include "PrinterProfiles.hpp"

#include "Filament.hpp"
namespace ColorMapper
{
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
const QList<PrinterPreset> &printerPresets()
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
       {"boxturtle", "Armored Turtle · BoxTurtle", 4, PrinterPreset::Feeder}};
   return tModels;
}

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
QString PrinterProfiles::outputTarget() const
{
   return mPrinters.at(mActive).mTargetId;
}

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
bool PrinterProfiles::operator==(const PrinterProfiles &aOther) const
{
   return mActive == aOther.mActive && mPrinters == aOther.mPrinters;
}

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
bool PrinterProfiles::contains(const QString &aName, int aSkip) const
{
   for (int tI = 0; tI < mPrinters.size(); ++tI)
   {
      if (tI != aSkip && mPrinters.at(tI).mName.compare(aName, Qt::CaseInsensitive) == 0)
      {
         return true;
      }
   }
   return false;
}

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
QVariantMap PrinterProfiles::toVariantMap() const
{
   QVariantList tItems;
   for (const PrinterProfile &tProfile : mPrinters)
   {
      QStringList tColors;
      for (int tI = 1; tI <= Project::MaxTools; ++tI)
      {
         tColors.append(tProfile.mColors.value(tI).name());
      }
      QVariantMap tItem;
      tItem["name"] = tProfile.mName;
      tItem["model"] = tProfile.mPreset;
      tItem["count"] = tProfile.mCount;
      tItem["wipeTower"] = int(tProfile.mTowerMode);
      tItem["targetId"] = tProfile.mTargetId;
      tItem["colors"] = tColors;
      tItem["filaments"] = tProfile.mFilaments.toVariantMap();
      tItems.append(tItem);
   }
   QVariantMap tData;
   tData["printers"] = tItems;
   tData["active"] = mActive;
   return tData;
}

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
bool PrinterProfiles::save(QSettings &aSettings) const
{
   aSettings.setValue("printer/profilesV1", toVariantMap());
   aSettings.sync();
   return aSettings.status() == QSettings::NoError;
}

//------------------------------------------------------------------------------
/**
 * @brief Restore compatible printer settings and valid spool colors.
 *
 * @details Older records have no tower field and therefore use Automatic.
 *
 * @param aEntry Destination initialized with the default palette.
 * @param aItem Stored settings for one printer.
 *
 * @return None.
 */
//------------------------------------------------------------------------------
static void restoreProfile(PrinterProfile &aEntry, const QVariantMap &aItem)
{
   for (const PrinterPreset &tPreset : printerPresets())
   {
      if (aItem.value("model").toString() == tPreset.mKey && tPreset.mCount == aEntry.mCount)
      {
         aEntry.mPreset = tPreset.mKey;
      }
   }
   const int tMode = aItem.value("wipeTower").toInt();
   if (tMode >= 0 && tMode <= int(WipeTowerMode::Disabled))
   {
      aEntry.mTowerMode = WipeTowerMode(tMode);
   }
   const QString tId = aItem.value("targetId").toString();
   if (!tId.isEmpty() && PrinterTarget::count(tId) == aEntry.mCount)
   {
      aEntry.mTargetId = tId;
   }
   const QJsonObject tDetails = QJsonObject::fromVariantMap(aItem.value("filaments").toMap());
   if (Filament::valid(tDetails))
   {
      aEntry.mFilaments = tDetails;
   }
   const QStringList tColors = aItem.value("colors").toStringList();
   for (int tJ = 0; tJ < tColors.size() && tJ < Project::MaxTools; ++tJ)
   {
      const QColor tColor(tColors.at(tJ));
      if (tColor.isValid())
      {
         aEntry.mColors[tJ + 1] = tColor;
      }
   }
}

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
void PrinterProfiles::load(QSettings &aSettings, const Palette &aDefaults)
{
   mPrinters.clear();
   mActive = 0;
   const QVariantMap tData = aSettings.value("printer/profilesV1").toMap();
   const QVariantList tItems = tData.value("printers").toList();
   for (int tI = 0; tI < tItems.size(); ++tI)
   {
      const QVariantMap tItem = tItems.at(tI).toMap();
      PrinterProfile tEntry{tItem.value("name").toString().trimmed(), "custom", tItem.value("count").toInt(), aDefaults,
                            QString()};
      if (tEntry.mName.isEmpty() || contains(tEntry.mName) || tEntry.mCount < 1 || tEntry.mCount > Project::MaxTools)
      {
         continue;
      }
      restoreProfile(tEntry, tItem);
      if (tI == tData.value("active").toInt())
      {
         mActive = mPrinters.size();
      }
      mPrinters.append(tEntry);
   }
   // Fall back to the legacy rack when the store yielded no usable named profile.
   if (mPrinters.isEmpty())
   {
      // Import the single rack from the Colors release on first launch.
      int tCount = aSettings.value("printer/toolCount", 8).toInt();
      if (tCount < 1 || tCount > Project::MaxTools)
      {
         tCount = 8;
      }
      PrinterProfile tLegacy{"My printer", "custom", tCount, aDefaults, QString()};
      for (int tI = 1; tI <= Project::MaxTools; ++tI)
      {
         QColor tColor(aSettings.value(QString("printer_tool_%1").arg(tI)).toString());
         if (tColor.isValid())
         {
            tLegacy.mColors[tI] = tColor;
         }
      }
      mPrinters.append(tLegacy);
   }
}
} // namespace ColorMapper

// UNCLASSIFIED
