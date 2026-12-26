// UNCLASSIFIED
// Copyright (c) 2026 Salt City Software
//------------------------------------------------------------------------------
/**
 * @file BedPlacement.cpp
 * @brief Place a complete build on a rectangular printer bed.
 * @date 2026-12-25
 *
 * @details Only build instances move. Each instance receives the same XY offset in model units, while
 *    wipe tower coordinates stay in millimeters.
 *
 * @param None. Inputs are documented on the individual functions.
 *
 * @return No file-level return value.
 */
//------------------------------------------------------------------------------
#include "BedPlacement.hpp"
#include "PrinterTarget.hpp"
#include "Validation.hpp"
#include <QDomDocument>
#include <QRectF>
#include <QPolygonF>

namespace ColorMapper
{
namespace
{
using Validation::require;

//------------------------------------------------------------------------------
/**
 * @brief Catalog beds are axis-aligned rectangles, some with nonzero origins.
 *
 * @details The bounding rectangle retains the minimum coordinates, which need not be zero.
 *
 * @param aShape Ordered XY corners from the printer's bed_shape setting.
 *
 * @return Bounding rectangle in printer coordinates, or an empty rectangle for a missing corner list.
 */
//------------------------------------------------------------------------------
QRectF rectangle(const QString &aShape)
{
   const QStringList tCorners = aShape.split(',');
   if (tCorners.size() != 4)
   {
      return {};
   }
   QPolygonF tPolygon;
   for (const QString &tCorner : tCorners)
   {
      const QStringList tXY = tCorner.split('x');
      tPolygon << QPointF(tXY.value(0).toDouble(), tXY.value(1).toDouble());
   }
   return tPolygon.boundingRect();
}

//------------------------------------------------------------------------------
/**
 * @brief Compute the footprint from transformed vertices, including repeated instances.
 *
 * @details Use all three corners of every world-space face so rotated parts and repeated references
 *    contribute to the extents.
 *
 * @param aScene Expanded scene in world coordinates.
 *
 * @return Minimum XY rectangle covering all face vertices.
 */
//------------------------------------------------------------------------------
QRectF footprint(const Scene &aScene)
{
   QVector3D tLow = aScene.mFaces.first().mA;
   QVector3D tHigh = tLow;
   for (const Face &tFace : aScene.mFaces)
   {
      for (const QVector3D &tPoint : {tFace.mA, tFace.mB, tFace.mC})
      {
         for (int tI = 0; tI < 3; ++tI)
         {
            tLow[tI] = qMin(tLow[tI], tPoint[tI]);
            tHigh[tI] = qMax(tHigh[tI], tPoint[tI]);
         }
      }
   }
   return QRectF(tLow.toPointF(), tHigh.toPointF());
}

//------------------------------------------------------------------------------
/**
 * @brief Reserve room beside or behind the build.
 *
 * @details Actual depth depends on slicing. Try a side strip first, then a rear strip. The reserved
 *    depth is an estimate until slicing.
 *
 * @param aBed Printable rectangle in millimeters.
 * @param aModel XY footprint of the assembled model.
 * @param aWidth Configured tower width in millimeters.
 * @param aBrim Extra clearance for the tower brim in millimeters.
 * @param aTower Receives the reserved tower origin.
 *
 * @return Space left for the model after reserving the tower and its clearance.
 */
//------------------------------------------------------------------------------
QRectF reserveTower(const QRectF &aBed, const QRectF &aModel, double aWidth, double aBrim, QPointF &aTower)
{
   const double tInset = aBrim + 3.;
   const double tWidth = aWidth + 2 * tInset;
   const double tDepth = 60. + 2 * tInset;
   require(tWidth <= aBed.width() && tDepth <= aBed.height(), "Wipe tower exceeds the selected bed.");
   if (aModel.width() + tWidth <= aBed.width())
   {
      aTower = QPointF(aBed.right() - tInset - aWidth, aBed.top() + tInset);
      return aBed.adjusted(0, 0, -tWidth, 0);
   }
   require(aModel.height() + tDepth <= aBed.height(),
           "No separate space for the wipe tower. Rearrange the source or choose a larger bed.");
   aTower = QPointF(aBed.left() + tInset, aBed.bottom() - tDepth + tInset);
   return aBed.adjusted(0, 0, 0, -tDepth);
}

//------------------------------------------------------------------------------
/**
 * @brief Resolve the tower once so layout and both export paths agree.
 *
 * @details INDX and XL use different print defaults despite both being tool changers. Leave unknown
 *    machines and Keep original printer under the file's control. An explicit profile choice wins even
 *    when the input file stores the opposite value.
 *
 * @param aProject Project supplying the original settings and selected target.
 * @param aPrinter Machine settings from the selected preset.
 *
 * @return Effective preference, or Automatic to retain the project setting.
 */
//------------------------------------------------------------------------------
WipeTowerMode towerPolicy(const Project &aProject, const QJsonObject &aPrinter)
{
   if (aProject.mOutputTower != WipeTowerMode::Automatic || aPrinter.isEmpty())
   {
      return aProject.mOutputTower;
   }
   const QString tModel = aPrinter.value("printer_model").toString();
   if (PrinterTarget::count(aProject.mOutputTarget) == 1 || tModel.contains("INDX"))
   {
      return WipeTowerMode::Disabled;
   }
   if (tModel.startsWith("XL") || aPrinter.value("single_extruder_multi_material").toString() == "1")
   {
      return WipeTowerMode::Enabled;
   }
   return WipeTowerMode::Automatic;
}
} // namespace

//------------------------------------------------------------------------------
/**
 * @brief Plan an export against the selected printer's usable rectangle.
 *
 * @details Resolve the tower before computing free space. Convert the final offset back to the mesh
 *    unit only once.
 *
 * @param aProject Project supplying the original settings and selected target.
 *
 * @return Placement and wipe tower policy for this save.
 */
//------------------------------------------------------------------------------
BedPlacement BedPlacement::plan(const Project &aProject)
{
   BedPlacement tPlan;
   const QJsonObject tPrinter = PrinterTarget::settings(aProject.mOutputTarget);
   tPlan.mMode = towerPolicy(aProject, tPrinter);
   const QMap<QString, QString> &tOptions = aProject.mBedSettings;
   const QRectF tOld = rectangle(tOptions.value("bed_shape"));
   const bool tOriginal = aProject.mOutputTarget.isEmpty();
   if (aProject.mScene.mFaces.isEmpty() ||
       (tOriginal && (tPlan.mMode != WipeTowerMode::Enabled || !tOld.isValid())))
   {
      // The option can still be serialized when there is no usable bed geometry.
      return tPlan;
   }
   // Choose a common millimeter frame before comparing the source and target rectangles.
   const QRectF tBed = tOriginal ? tOld : rectangle(tPrinter.value("bed_shape").toString());
   Validation::require(tBed.isValid(), "Missing target bed dimensions.");
   // Scene vertices retain the native model unit. Printer options are always mm.
   static const QMap<QString, double> tUnits{{"micron", .001}, {"millimeter", 1.}, {"centimeter", 10.},
                                             {"inch", 25.4}, {"foot", 304.8}, {"meter", 1000.}};
   const double tScale = tUnits.value(tOptions.value("unit").toLower(), 1.);
   const QRectF tRaw = footprint(aProject.mScene);
   const QRectF tModel(tRaw.topLeft() * tScale, tRaw.size() * tScale);
   const bool tChanged = (!tOriginal && !aProject.mPrinterModel.isEmpty() &&
                          aProject.mPrinterModel != tPrinter.value("printer_model").toString()) ||
                         (tOld.isValid() && tOld != tBed) || aProject.needsConversion();
   const bool tWasEnabled = tOptions.value("wipe_tower") == "1";
   // The effective tower policy changes how much of the bed belongs to the model.
   const bool tTower = tPlan.mMode == WipeTowerMode::Enabled ||
                       (tPlan.mMode == WipeTowerMode::Automatic && tWasEnabled);
   const double tWidth = qMax(1., tOptions.value("wipe_tower_width", "60").toDouble());
   const double tBrim = qMax(0., tOptions.value("wipe_tower_brim_width", "3").toDouble());
   const QPointF tOrigin(tOptions.value("xml_x", tOptions.value("wipe_tower_x")).toDouble(),
                         tOptions.value("xml_y", tOptions.value("wipe_tower_y")).toDouble());
   const QRectF tBox(tOrigin, QSizeF(tWidth, 60));
   if (!tChanged && tTower == tWasEnabled && tBed.contains(tModel.topLeft()) && tBed.contains(tModel.bottomRight()) &&
       (!tTower || (tBed.contains(tBox) && !tBox.intersects(tModel))))
   {
      return tPlan;
   }
   // Reject oversized groups before shifting any of their individual instances.
   Validation::require(tModel.width() <= tBed.width() && tModel.height() <= tBed.height(),
                       "The layout exceeds the selected bed. Rearrange the parts or choose a larger printer.");
   const QRectF tSpace = tTower ? reserveTower(tBed, tModel, tWidth, tBrim, tPlan.mTower) : tBed;
   tPlan.mMoveTower = tTower;
   tPlan.mDelta = (tSpace.center() - tModel.center()) / tScale;
   return tPlan;
}

//------------------------------------------------------------------------------
/**
 * @brief Translate the last row of a build instance without changing its basis.
 *
 * @details Indices 9 and 10 contain the row-vector XY translation. Leave the nine basis coefficients
 *    and Z position untouched.
 *
 * @param aAttributes Build item attributes updated in place.
 *
 * @return None.
 */
//------------------------------------------------------------------------------
void BedPlacement::translate(QXmlStreamAttributes &aAttributes) const
{
   QString tText = aAttributes.value("transform").toString().simplified();
   if (tText.isEmpty())
   {
      tText = "1 0 0 0 1 0 0 0 1 0 0 0";
   }
   QStringList tMatrix = tText.split(' ');
   Validation::require(tMatrix.size() == 12, "Invalid build item transform.");
   tMatrix[9] = QString::number(tMatrix.at(9).toDouble() + mDelta.x(), 'g', 15);
   tMatrix[10] = QString::number(tMatrix.at(10).toDouble() + mDelta.y(), 'g', 15);
   for (int tI = 0; tI < aAttributes.size(); ++tI)
   {
      if (aAttributes.at(tI).qualifiedName() == QLatin1String("transform"))
      {
         aAttributes.removeAt(tI);
         break;
      }
   }
   aAttributes.append("transform", tMatrix.join(' '));
}

//------------------------------------------------------------------------------
/**
 * @brief Keep the legacy tower coordinates aligned with the separate XML record.
 *
 * @details Replace matching keys as a group to avoid conflicting settings from duplicate lines.
 *
 * @param aData Input bytes for this record or fixture.
 *
 * @return Slicer settings with the requested tower options applied.
 */
//------------------------------------------------------------------------------
QByteArray BedPlacement::settings(const QByteArray &aData) const
{
   if (!mMoveTower && mMode == WipeTowerMode::Automatic)
   {
      return aData;
   }
   QStringList tLines = QString::fromUtf8(aData).split('\n');
   const QRegularExpression tFlag("^\\s*;?\\s*wipe_tower\\s*=");
   const QRegularExpression tKeys("^\\s*;?\\s*wipe_tower_(x|y|rotation_angle)\\s*=");
   for (int tI = tLines.size() - 1; tI >= 0; --tI)
   {
      const QString &tLine = tLines.at(tI);
      if ((mMode != WipeTowerMode::Automatic && tFlag.match(tLine).hasMatch()) ||
          (mMoveTower && tKeys.match(tLine).hasMatch()))
      {
         tLines.removeAt(tI);
      }
   }
   if (mMode != WipeTowerMode::Automatic)
   {
      tLines << (mMode == WipeTowerMode::Enabled ? "; wipe_tower = 1" : "; wipe_tower = 0") << "";
   }
   if (mMoveTower)
   {
      tLines << "; wipe_tower_x = " + QString::number(mTower.x())
             << "; wipe_tower_y = " + QString::number(mTower.y()) << "; wipe_tower_rotation_angle = 0" << "";
   }
   return tLines.join('\n').toUtf8();
}

//------------------------------------------------------------------------------
/**
 * @brief Read or replace the primary plate's tower coordinates.
 *
 * @details Edit only the primary bed record. Other beds keep their own positions.
 *
 * @param aData Input bytes for this record or fixture.
 * @param aProject Project receiving coordinates read from the original tower record.
 *
 * @return Original XML or the updated primary bed record.
 */
//------------------------------------------------------------------------------
QByteArray BedPlacement::towerXml(const QByteArray &aData, Project &aProject) const
{
   QDomDocument tDoc;
   if (aData.contains("<!DOCTYPE") || !tDoc.setContent(aData))
   {
      Validation::require(!mMoveTower, "Cannot relocate malformed wipe tower metadata.");
      return aData;
   }
   const QDomNodeList tNodes = tDoc.elementsByTagName("wipe_tower_information");
   bool tFound = false;
   for (int tI = 0; tI < tNodes.size(); ++tI)
   {
      QDomElement tElement = tNodes.at(tI).toElement();
      if (tElement.attribute("bed_idx", "0") != "0")
      {
         continue;
      }
      tFound = true;
      aProject.mBedSettings["xml_x"] = tElement.attribute("position_x");
      aProject.mBedSettings["xml_y"] = tElement.attribute("position_y");
      if (mMoveTower)
      {
         tElement.setAttribute("position_x", QString::number(mTower.x()));
         tElement.setAttribute("position_y", QString::number(mTower.y()));
         tElement.setAttribute("rotation_deg", "0");
      }
   }
   Validation::require(!mMoveTower || tFound, "Missing primary wipe tower position.");
   return mMoveTower ? tDoc.toByteArray() : aData;
}
} // namespace ColorMapper
// UNCLASSIFIED
