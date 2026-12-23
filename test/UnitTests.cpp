// UNCLASSIFIED
// Copyright (c) 2026 Salt City Software
/** @file UnitTests.cpp */

#include "ColorMix.hpp"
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
/**
 * Fail a case without relying on debug assertions.
 * @param aPassed Condition under test.
 * @param aDiagnostic Failed expectation.
 */
void verify(bool aPassed, const char *aDiagnostic)
{
   if (!aPassed)
   {
      throw std::runtime_error(aDiagnostic);
   }
}

/** Exercise every representable leaf, including the legacy to extended transition. */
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

/** Truncated extended leaves and tool IDs outside the byte range must fail. */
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

/** Confirm that a sparse plate ID survives both selection and file naming. */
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

/** Verify physical matching for exact, reordered, and many-to-one source palettes. */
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

/** Check recipe ordering, invalid references and virtual slot numbering. */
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

/** Check XML conversion bounds and the precedence of child metadata. */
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

/**
 * Run the case requested by CTest.
 * @param aCount Argument count.
 * @param aArguments Executable and case name.
 * @return Zero for a passing case.
 */
int main(int aCount, char *aArguments[])
{
   const QMap<QString, void (*)()> tTests{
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
