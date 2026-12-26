// UNCLASSIFIED
// Copyright (c) 2026 Salt City Software
//------------------------------------------------------------------------------
/**
 * @file UnitTests.cpp
 * @brief Run focused model and codec checks selected by name.
 * @date 2026-12-25
 *
 * @details The executable dispatches individual cases for CTest and reports failed expectations even
 *    in optimized builds.
 *
 * @param None. Inputs are documented on the individual functions.
 *
 * @return No file-level return value.
 */
//------------------------------------------------------------------------------

#include "ColorMix.hpp"
#include "Filament.hpp"
#include <QTemporaryDir>
#include "PaintCodec.hpp"
#include "PrinterProfiles.hpp"
#include "StudioModel.hpp"
#include <QFileInfo>
#include <algorithm>
#include <iostream>
#include <stdexcept>

namespace ColorMapper
{
namespace
{
//------------------------------------------------------------------------------
/**
 * @brief Fail a case without relying on debug assertions.
 *
 * @details Use a diagnostic rather than a debug-only assertion so release builds check the same
 *    conditions.
 *
 * @param aPassed Condition under test.
 * @param aDiagnostic Failed expectation.
 *
 * @return None.
 */
//------------------------------------------------------------------------------
void verify(bool aPassed, const char *aDiagnostic)
{
   if (!aPassed)
   {
      throw std::runtime_error(aDiagnostic);
   }
}

//------------------------------------------------------------------------------
/**
 * @brief Exercise every representable leaf, including the legacy to extended transition.
 *
 * @details The entire supported range must survive encoding and decoding.
 *
 * @param None.
 *
 * @return None.
 */
//------------------------------------------------------------------------------
void paintLeaves()
{
   for (int tTool = 0; tTool <= Project::MaxDestinations; ++tTool)
   {
      QString tPaint;
      bool tExtended = false;
      PaintCodec::append(tPaint, tTool, tExtended);
      verify(tExtended == (tTool >= 17), "Wrong paint version at the encoding boundary");
      std::reverse(tPaint.begin(), tPaint.end());
      int tCursor = tPaint.size();
      const int tRoot = PaintCodec::digit(tPaint, tCursor);
      const PaintCodec::Format tFormat = PaintCodec::version(tExtended ? "2" : "1");
      verify(PaintCodec::leaf(tRoot, tPaint, tCursor, tFormat) == tTool && tCursor == 0, "Leaf round trip");
   }
   int tCursor = 1;
   verify(PaintCodec::leaf(12, "E", tCursor, PaintCodec::Legacy) == 17, "Legacy EC");
   tCursor = 2;
   verify(PaintCodec::leaf(12, "2F", tCursor, PaintCodec::Studio) == 20, "Studio continuation");
}

//------------------------------------------------------------------------------
/**
 * @brief Truncated extended leaves and tool IDs outside the byte range must fail.
 *
 * @details A malformed paint sequence must fail without producing a plausible destination.
 *
 * @param None.
 *
 * @return None.
 */
//------------------------------------------------------------------------------
void invalidPaint()
{
   for (int tTool : {-1, 256})
   {
      QString tPaint;
      bool tExtended = false;
      bool tRejected = false;
      try
      {
         PaintCodec::append(tPaint, tTool, tExtended);
      }
      catch (const std::runtime_error &)
      {
         tRejected = true;
      }
      verify(tRejected && tPaint.isEmpty(), "Invalid tool changed the paint stream");
   }
   for (const QString &tText : QStringList{"", "X", "E", "1E", "FFE"})
   {
      int tCursor = tText.size();
      bool tRejected = false;
      try
      {
         PaintCodec::leaf(12, tText, tCursor, PaintCodec::Extended);
      }
      catch (const std::runtime_error &)
      {
         tRejected = true;
      }
      verify(tRejected, "Invalid or truncated paint accepted");
   }
}

//------------------------------------------------------------------------------
/**
 * @brief Confirm that a sparse plate ID survives both selection and file naming.
 *
 * @details Keep a plate's label separate from its numeric archive ID.
 *
 * @param None.
 *
 * @return None.
 */
//------------------------------------------------------------------------------
void plateNames()
{
   Project tProject;
   tProject.mPath = "Fish.v2.3MF";
   verify(QFileInfo(tProject.suggestedName()).fileName() == "Fish.v2_mapped.3mf", "Lost compound base name");
   tProject.mPlates = {{1, "Left"}, {8, "Right"}};
   tProject.mMultiplePlates = true;
   verify(tProject.needsPlate(), "Plate choice skipped");
   tProject.mPlate = 8;
   verify(!tProject.needsPlate(), "Plate choice repeated");
   verify(QFileInfo(tProject.suggestedName()).fileName() == "Fish.v2_plate8_mapped.3mf", "Wrong plate suffix");
   tProject.mFormat = Project::Studio;
   verify(tProject.isStudio() && !tProject.needsConversion(), "Format and conversion state confused");
   tProject.mConvertedModel = "<model/>";
   verify(tProject.needsConversion(), "Missing converted geometry");
}

//------------------------------------------------------------------------------
/**
 * @brief Check local updates, rollback protection, profile validation and corrupt input.
 *
 * @details Validate catalog records before replacing a working local file.
 *
 * @param None.
 *
 * @return None.
 */
//------------------------------------------------------------------------------
void filamentCatalog()
{
   // Keep temporary files scoped to this operation so failures also clean them up.
   QTemporaryDir tFolder;
   verify(tFolder.isValid(), "Temporary directory");
   const QString tFile = tFolder.filePath("catalog.json");
   const QByteArray tFirst =
       R"({"source":"hueforge","version":1,"lastSynced":"2026-02-01T00:00:00.000Z","entryCount":1,"entries":[{"id":"pla","brand":"Example","material":"PLA","name":"Red","hex":"#ff0000","td":1.25}]})";
   const QByteArray tNext = QByteArray(tFirst).replace("02-01", "02-02");
   verify(Filament::Catalog::install(tFile, "hueforge", tFirst), "First download");
   verify(!Filament::Catalog::install(tFile, "hueforge", tFirst), "Unchanged snapshot");
   verify(Filament::Catalog::install(tFile, "hueforge", tNext), "New snapshot");
   verify(!Filament::Catalog::install(tFile, "hueforge", tFirst), "Older snapshot installed");
   for (const QByteArray &tBad : QList<QByteArray>{QByteArray("truncated"), QByteArray(tNext).replace("ff0000", "xyz"),
                                                   QByteArray(tNext).replace("hueforge", "openprinttag"),
                                                   QByteArray(tNext).replace("1.25", "-1")})
   {
      bool tRejected = false;
      try
      {
         Filament::Catalog::install(tFile, "hueforge", tBad);
      }
      catch (const std::runtime_error &)
      {
         tRejected = true;
      }
      verify(tRejected && Filament::Catalog::read(tFile) == tNext, "Invalid update damaged the catalog");
   }
   verify(!Filament::valid({{"37", QJsonObject()}}) && !Filament::valid({{"1", QJsonObject{{"eligible", "false"}}}}),
          "Malformed profile");
}

//------------------------------------------------------------------------------
/**
 * @brief Check the optical estimate against a known discrete recipe and preserve true ratios.
 *
 * @details Compare predicted colors as the visibility of individual ingredients changes.
 *
 * @param None.
 *
 * @return None.
 */
//------------------------------------------------------------------------------
void opticalMix()
{
   const Palette tRack{{1, QColor("#ff0000")}, {2, QColor("#0000ff")}};
   FilamentOptics tInput;
   tInput.mColors = tRack;
   tInput.read("layer_height", "0.1");
   tInput.read("filament_opacity", "opaque;transparent");
   tInput.read("filament_td", "0.2;8");
   const OpticalWeights tWeights = tInput.weights(tRack);
   verify(tWeights.value(1) > 1 && tWeights.value(2) < 1, "Relative optical contributions");
   const QJsonArray tParts{QJsonObject{{"extruder", 1}, {"ratio", .5}}, QJsonObject{{"extruder", 2}, {"ratio", .5}}};
   const QJsonObject tRecipe{{"kind", "fullspectrum"}, {"components", tParts}};
   const QColor tBase = ColorMix::preview(tRecipe, tRack);
   const QColor tAdjusted = ColorMix::preview(tRecipe, tRack, tWeights);
   verify(tBase != tAdjusted && tAdjusted.red() > tBase.red(), "Opaque red should contribute more");
   tInput.read("layer_height", "0.30");
   verify(ColorMix::preview(tRecipe, tRack, tInput.weights(tRack)) != tAdjusted, "Layer sensitivity");
   verify(tInput.weights(Palette{{1, Qt::green}}).isEmpty(), "Unrelated source metadata used");
   const QJsonObject tSlot{{"optics", "Transparent"}, {"td", 9}};
   verify(tInput.weights(tRack, {{"1", tSlot}}).value(1) < 1, "Loaded spool precedence");
   verify(FilamentOptics().weights(tRack).isEmpty(), "Missing optical metadata");
   const QJsonObject tSaved =
       ColorMix::encode(tRack, {tRecipe}, tWeights).value("virtual_extruders").toArray().at(0).toObject();
   verify(tSaved.value("components") == tParts && QColor(tSaved.value("color").toString()) == tAdjusted,
          "Recipe or exported estimate changed");
   const Palette tSource{{1, tBase}};
   const ColorMix::Plan tPlan = ColorMix::match(Project(), tSource, tRack, {}, {}, ColorMix::Mode::All, tWeights);
   const QJsonObject tWinner = tPlan.mMixes.at(0).toObject();
   verify(tWinner.value("components") != tParts && ColorMix::preview(tWinner, tRack, tWeights) != tAdjusted,
          "Optical matching ignored");
   verify(ColorMix::destinations(tRack, tPlan.mMixes, tWeights).value(3) == ColorMix::preview(tWinner, tRack, tWeights),
          "Displayed colors disagree");
}

//------------------------------------------------------------------------------
/**
 * @brief Verify physical matching for exact, reordered, and many-to-one source palettes.
 *
 * @details Test assignment constraints on a rack containing only physical spools.
 *
 * @param None.
 *
 * @return None.
 */
//------------------------------------------------------------------------------
void physicalTools()
{
   const Palette tRack{{1, Qt::blue}, {2, Qt::red}};
   const Palette tSource{{2, Qt::red}, {7, Qt::blue}, {25, Qt::blue}};
   verify(Project::nearestTool(Qt::red, tRack) == 2, "Red assigned to blue");
   verify(Project::match(tSource, tRack) == Mapping{{2, 2}, {7, 1}, {25, 1}}, "Many-to-one mapping");
   const Palette tPair{{1, Qt::red}, {2, Qt::blue}};
   verify(Project::match(tPair, tRack) == Mapping{{1, 2}, {2, 1}}, "Distinct matching");
   PrinterProfile tPrinter{"Desk", "custom", 1, tRack, QString()};
   verify(tPrinter.rack() == Palette{{1, Qt::blue}}, "Hidden slot became available");
   tPrinter.mCount = 2;
   verify(tPrinter.rack() == tRack, "Changing count erased a spool");
}

//------------------------------------------------------------------------------
/**
 * @brief Check recipe ordering, invalid references and virtual slot numbering.
 *
 * @details A virtual destination must refer to a valid physical recipe.
 *
 * @param None.
 *
 * @return None.
 */
//------------------------------------------------------------------------------
void virtualTools()
{
   const Palette tRack{{1, Qt::blue}, {2, Qt::red}};
   const QJsonArray tParts{QJsonObject{{"extruder", 1}, {"ratio", 0.3}}, QJsonObject{{"extruder", 2}, {"ratio", 0.7}}};
   const QJsonObject tMix{{"kind", "fullspectrum"}, {"components", tParts}, {"id", 12}};
   const QJsonArray tList{tMix};
   verify(ColorMix::valid(tList, 2) && !ColorMix::valid(tList, 1), "Recipe references");
   verify(!ColorMix::valid(tList, 255), "Virtual tool overflow");
   verify(ColorMix::indexOf(tList, 12) == 0 && ColorMix::indexOf(tList, 3) == -1, "Imported recipe ID");
   verify(!ColorMix::gradient(tMix) && ColorMix::gradient({{"kind", "gradient"}}), "Gradient detection");
   const Palette tDestinations = ColorMix::destinations(tRack, tList);
   verify(tDestinations.size() == 3 && tDestinations.value(3).isValid() &&
              tDestinations.value(3) == ColorMix::preview(tMix, tRack),
          "Virtual slot color");
   verify(!ColorMix::preview(tMix, {}).isValid(), "Unknown ingredients produced a color");
}

//------------------------------------------------------------------------------
/**
 * @brief Check XML conversion bounds and the precedence of child metadata.
 *
 * @details Invalid reference and transform inputs must be rejected before geometry expansion.
 *
 * @param None.
 *
 * @return None.
 */
//------------------------------------------------------------------------------
void modelValues()
{
   verify(StudioImport::number("17", 1) == 17 && StudioImport::coordinate("-2.5") == -2.5f, "Numeric conversion");
   QDomDocument tDoc;
   tDoc.setContent(QStringLiteral("<plate name='outer' id='4'><metadata key='name' value=' Pair '/></plate>"));
   verify(StudioImport::field(tDoc.documentElement(), "name") == "Pair", "Metadata precedence");
   verify(StudioImport::field(tDoc.documentElement(), "id") == "4", "Attribute fallback");
   for (const QString &tValue : QStringList{"nan", "1e10", "junk"})
   {
      bool tRejected = false;
      try
      {
         StudioImport::coordinate(tValue);
      }
      catch (const std::runtime_error &)
      {
         tRejected = true;
      }
      verify(tRejected, "Invalid transform accepted");
   }
}
} // namespace
} // namespace ColorMapper

//------------------------------------------------------------------------------
/**
 * @brief Run the case requested by CTest.
 *
 * @details Select the named check from the command line so CTest can report it independently.
 *
 * @param aCount Argument count.
 * @param aArguments Executable and case name.
 *
 * @return Zero for a passing case.
 */
//------------------------------------------------------------------------------
int main(int aCount, char *aArguments[])
{
   const QMap<QString, void (*)()> tTests{
       {"OpticalMix", ColorMapper::opticalMix},     {"FilamentCatalog", ColorMapper::filamentCatalog},
       {"PaintLeaves", ColorMapper::paintLeaves},   {"InvalidPaint", ColorMapper::invalidPaint},
       {"PlateNames", ColorMapper::plateNames},     {"PhysicalTools", ColorMapper::physicalTools},
       {"VirtualTools", ColorMapper::virtualTools}, {"ModelValues", ColorMapper::modelValues}};
   const QString tCase = aCount == 2 ? QString::fromUtf8(aArguments[1]) : QString();
   int tResult = 1;
   try
   {
      if (tTests.contains(tCase))
      {
         tTests.value(tCase)();
         tResult = 0;
      }
   }
   catch (const std::exception &aError)
   {
      std::cerr << aError.what() << std::endl;
   }
   return tResult;
}

// UNCLASSIFIED
