// UNCLASSIFIED
// Copyright (c) 2026 Salt City Software
//------------------------------------------------------------------------------
/**
 * @file StudioImport.cpp
 * @brief Resolve external model references and convert selected plates.
 * @date 2026-12-25
 *
 * @details Converter::read identifies the format and the selected build instances. parse() indexes
 *    resources within each model member. collect() follows references and accumulates placement
 *    transforms. assemble() writes the model and its volume ranges in lockstep. An object ID is local
 *    to its model member. A build occurrence identifies a placement of that object. Keep these
 *    identities separate when filtering plates or resolving a reference to another file.
 *
 * @param None. Inputs are documented on the individual functions.
 *
 * @return No file-level return value.
 */
//------------------------------------------------------------------------------

#include "MeshLimits.hpp"
#include "StudioModel.hpp"
#include "ObjImport.hpp"
#include "Validation.hpp"
#include "PaintCodec.hpp"
#include <algorithm>
#include "StudioImport.hpp"
#include <QDir>
#include <QFileInfo>
#include <QDomDocument>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMatrix4x4>
#include <QXmlStreamReader>
#include <QXmlStreamWriter>
#include <cmath>
#include <memory>
#include <stdexcept>

namespace ColorMapper
{
namespace StudioImport
{
namespace
{
const QString tRoot = "3d/3dmodel.model";
const QString tSettings = "metadata/project_settings.config";
const QString tParts = "metadata/model_settings.config";

using InstanceKey = QPair<int, int>;

//------------------------------------------------------------------------------
/**
 * @brief Import state shared while resolving model entries and constructing Prusa volumes.
 *
 * @details Identifiers are local to a model member. Follow component relationships before assigning
 *    volume offsets in the output mesh.
 *
 * @param None.
 *
 * @return Not applicable to a type declaration.
 */
//------------------------------------------------------------------------------
class Converter
{
   zip_t *mZip;
   LoadProgress *mProgress;
   QMap<QString, zip_uint64_t> mEntries;
   QMap<QString, QMap<int, Object>> mFiles;
   QMap<int, SettingsForObject> mSettings;
   QVector<Reference> mItems;
   QMap<int, QSet<InstanceKey>> mPlates;
   QSet<InstanceKey> mWanted;
   QMap<int, int> mOccurrences;
   QSet<int> mUnsupported;
   bool mFilter = false;
   QVector3D mBedMin, mBedMax;
   bool mHasBed = false;
   int mVisits = 0, mTriangles = 0, mVertices = 0;
   int mWritten = 0, mPoints = 0;
   qint64 mPaint = 0;
   bool mExtendedPaint = false;

   Project *mProject = nullptr;
   int mNextTool = 0, mUnknown = 0;
   QString mRoot = tRoot;
   bool mNativePaint = false;

   /** Standard property indices start at zero and are local to a resource.
   * Keep separate entries even when two materials share a display color. */
   using Groups = QMap<int, QVector<int>>;

   //------------------------------------------------------------------------------
   /**
    * @brief Resolve a local material property to a source tool.
    *
    * @details Keep material properties indexed within their owning model resource.
    *
    * @param aGroups Material tables indexed by resource ID within this member.
    * @param aPid Material resource ID.
    * @param aIndex Zero-based property within the resource.
    *
    * @return One-based source tool for the property.
    * @throws std::runtime_error If the referenced project data is invalid or unsupported.
    */
   //------------------------------------------------------------------------------
   int material(const Groups &aGroups, int aPid, int aIndex) const
   {
      const Groups::const_iterator tGroup = aGroups.constFind(aPid);
      Validation::require(tGroup != aGroups.constEnd(),
                          "Unsupported or missing 3MF material resource. Use base materials or color groups.");
      Validation::require(aIndex >= 0 && aIndex < tGroup->size(), "3MF material index out of range.");
      return tGroup->at(aIndex);
   }

   //------------------------------------------------------------------------------
   /**
    * @brief Register the colors for one base material or color group.
    *
    * @details Resource groups associate local indices with color or material records.
    *
    * @param aReader XML stream positioned at the current start element.
    * @param aGroups Material tables indexed by resource ID within this member.
    *
    * @return None.
    * @throws std::runtime_error If the referenced project data is invalid or unsupported.
    */
   //------------------------------------------------------------------------------
   void readGroup(QXmlStreamReader &aReader, Groups &aGroups)
   {
      const bool tBase = aReader.name() == QLatin1String("basematerials");
      const int tPid = number(aReader.attributes().value("id").toString(), 1);
      Validation::require(!aGroups.contains(tPid), "Duplicate 3MF material group.");
      QVector<int> &tSlots = aGroups[tPid];
      while (aReader.readNextStartElement())
      {
         if (aReader.name() == QLatin1String(tBase ? "base" : "color"))
         {
            QString tHex = aReader.attributes().value(tBase ? "displaycolor" : "color").toString().trimmed();
            Validation::require(tHex.startsWith('#') && (tHex.size() == 7 || tHex.size() == 9) &&
                                    QColor(tHex).isValid(),
                                "Invalid 3MF display color.");
            Validation::require(++mNextTool <= Project::MaxDestinations,
                                "More than 255 material entries. Reduce the palette first.");
            mProject->mColors[mNextTool] = QColor(tHex.left(7));
            tSlots.append(mNextTool);
         }
         aReader.skipCurrentElement();
      }
   }

   //------------------------------------------------------------------------------
   /**
    * @brief Convert flat properties exactly.
    *
    * @details For interpolated vertex colors use one corner region per vertex and the majority color
    *    at the center. With three different colors the first vertex breaks the tie. A triangle can
    *    override properties inherited from its object.
    *
    * @param aGroups Material tables indexed by resource ID within this member.
    * @param aAttr Attributes of the current XML element.
    * @param aObject Current mesh object.
    *
    * @return Paint string representing the face property.
    * @throws std::runtime_error If the referenced project data is invalid or unsupported.
    */
   //------------------------------------------------------------------------------
   QString facePaint(const Groups &aGroups, const QXmlStreamAttributes &aAttr, Object &aObject)
   {
      const int tPid = aAttr.hasAttribute("pid") ? number(aAttr.value("pid").toString(), 1) : aObject.mPid;
      const int tIndex = aAttr.hasAttribute("p1")       ? number(aAttr.value("p1").toString())
                         : aAttr.hasAttribute("pindex") ? number(aAttr.value("pindex").toString())
                                                        : aObject.mIndex;
      const int tA = material(aGroups, tPid, tIndex);
      const int tB = aAttr.hasAttribute("p2") ? material(aGroups, tPid, number(aAttr.value("p2").toString())) : tA;
      const int tC = aAttr.hasAttribute("p3") ? material(aGroups, tPid, number(aAttr.value("p3").toString())) : tA;
      if (!aObject.mFirstPaint)
      {
         aObject.mFirstPaint = tA;
      }
      return cornerPaint(tA, tB, tC);
   }

   //------------------------------------------------------------------------------
   /**
    * @brief Encode the three corner tools using Prusa's reverse paint traversal.
    *
    * @details Preserve differing corner colors by subdividing the visible triangle.
    *
    * @param aA First corner and tie breaker for the central region.
    * @param aB Second corner.
    * @param aC Third corner.
    *
    * @return Uniform or four-region triangle paint.
    */
   //------------------------------------------------------------------------------
   QString cornerPaint(int aA, int aB, int aC)
   {
      QString tPaint;
      if (aA != aB || aB != aC)
      {
         mProject->mVertexColors = true;
         tPaint += '3';
         PaintCodec::append(tPaint, aB == aC ? aB : aA, mExtendedPaint);
         PaintCodec::append(tPaint, aC, mExtendedPaint);
         PaintCodec::append(tPaint, aB, mExtendedPaint);
      }
      PaintCodec::append(tPaint, aA, mExtendedPaint);
      std::reverse(tPaint.begin(), tPaint.end());
      return tPaint;
   }

   //------------------------------------------------------------------------------
   /**
    * @brief Index both forms of embedded Cura material names.
    *
    * @details Cura material records may provide a color when no global palette is available.
    *
    * @param aPath Archive member containing a Cura material.
    * @param aMaterials Exact filename stems mapped to colors.
    * @param aXmlMaterials Fallback aliases with the extra XML suffix removed.
    *
    * @return None.
    * @throws std::runtime_error If the referenced project data is invalid or unsupported.
    */
   //------------------------------------------------------------------------------
   void readCuraMaterial(const QString &aPath, QMap<QString, QColor> &aMaterials, QMap<QString, QColor> &aXmlMaterials)
   {
      // Read the member incrementally so geometry can be processed in document order.
      QXmlStreamReader tXml(entry(aPath));
      while (!tXml.atEnd())
      {
         tXml.readNext();
         Validation::require(!tXml.isDTD(), "Unsupported Cura material DTD.");
         if (tXml.isStartElement() && tXml.name() == QLatin1String("color_code"))
         {
            const QColor tColor(tXml.readElementText().trimmed());
            if (tColor.isValid())
            {
               // Cura writes both NAME.fdm_material and NAME.xml.fdm_material.
               // Keep exact stems first, including material IDs containing dots.
               const QString tStem = QFileInfo(aPath).completeBaseName();
               aMaterials[tStem] = tColor;
               if (tStem.endsWith(".xml"))
               {
                  aXmlMaterials[tStem.left(tStem.size() - 4)] = tColor;
               }
            }
         }
      }
   }

   //------------------------------------------------------------------------------
   /**
    * @brief Cura stores zero-based extruder positions.
    *
    * @details Only use colors explicitly embedded in this archive, never guess from a local profile
    *    name. Collect per-mesh settings before assigning source IDs.
    *
    * @param None.
    *
    * @return None.
    * @throws std::runtime_error If the referenced project data is invalid or unsupported.
    */
   //------------------------------------------------------------------------------
   void curaSettings()
   {
      QMap<QString, QColor> tMaterials;
      QMap<QString, QColor> tXmlMaterials;
      QMap<int, QString> tProfiles;
      for (const QString &tPath : mEntries.keys())
      {
         if (!tPath.startsWith("cura/"))
         {
            continue;
         }
         if (tPath.endsWith(".fdm_material"))
         {
            readCuraMaterial(tPath, tMaterials, tXmlMaterials);
         }
         else if (tPath.endsWith(".extruder.cfg") || tPath.endsWith(".inst.cfg"))
         {
            QMap<QString, QString> tFields;
            QString tSection;
            const QStringList tLines = QString::fromUtf8(entry(tPath)).split('\n');
            for (const QString &tLine : tLines)
            {
               const QString tText = tLine.trimmed();
               const int tEq = tText.indexOf('=');
               if (tText.startsWith('[') && tText.endsWith(']'))
               {
                  tSection = tText.mid(1, tText.size() - 2);
               }
               else if (tEq > 0)
               {
                  tFields[tSection + "/" + tText.left(tEq).trimmed()] = tText.mid(tEq + 1).trimmed();
               }
            }
            bool tOk = false;
            const int tPosition = tFields.value("metadata/position").toInt(&tOk);
            if (!tOk || tPosition < 0 || tPosition >= 255)
            {
               continue;
            }
            const int tTool = tPosition + 1;
            if (tFields.contains("containers/4"))
            {
               tProfiles[tTool] = tFields.value("containers/4").toLower();
            }
            for (const QString &tKey : {QString("metadata/color_code"), QString("values/material_color"),
                                        QString("values/material_color_code"), QString("values/color_code")})
            {
               const QColor tColor(tFields.value(tKey));
               if (tColor.isValid())
               {
                  mProject->mColors[tTool] = tColor;
               }
            }
         }
      }
      // Resolve the material records associated with each Cura print core.
      for (int tTool : tProfiles.keys())
      {
         const QString tId = tProfiles.value(tTool);
         const QColor tColor = tMaterials.value(tId, tXmlMaterials.value(tId));
         if (!mProject->mColors.contains(tTool) && tColor.isValid())
         {
            mProject->mColors[tTool] = tColor;
         }
      }
   }

   //------------------------------------------------------------------------------
   /**
    * @brief Convert Studio continuation digits before assembling a Prusa model.
    *
    * @details Never treat Studio's EC (T17) as a Prusa version 2 prefix. Decode the source paint
    *    before emitting a Prusa-compatible tree.
    *
    * @param aPaint Source triangle paint string.
    * @param aFormat Encoding used for leaf tool IDs.
    *
    * @return Paint tree encoded for PrusaSlicer.
    * @throws std::runtime_error If the referenced project data is invalid or unsupported.
    */
   //------------------------------------------------------------------------------
   QString convertPaint(const QString &aPaint, PaintCodec::Format aFormat)
   {
      if (!aPaint.contains(QLatin1String("EC"), Qt::CaseInsensitive) &&
          !aPaint.contains(QLatin1String("FC"), Qt::CaseInsensitive))
      {
         return aPaint;
      }
      QString tResult;
      int tCursor = aPaint.size();
      while (tCursor)
      {
         const int tCode = PaintCodec::digit(aPaint, tCursor);
         if (tCode & 3)
         {
            tResult += aPaint.at(tCursor);
         }
         else
         {
            PaintCodec::append(tResult, PaintCodec::leaf(tCode, aPaint, tCursor, aFormat), mExtendedPaint);
         }
      }
      std::reverse(tResult.begin(), tResult.end());
      return tResult;
   }
   quint64 mBudget = 1024ULL * 1024 * 1024;

   //------------------------------------------------------------------------------
   /**
    * @brief Forward the current import stage to the optional progress receiver.
    *
    * @details Keep progress updates within the import interval assigned by the caller.
    *
    * @param aValue Completion percentage for this pass.
    * @param aStage Progress message shown by the user interface.
    *
    * @return None.
    */
   //------------------------------------------------------------------------------
   void progress(int aValue, const QString &aStage)
   {
      if (mProgress)
      {
         mProgress->report(aValue, aStage);
      }
   }

   //------------------------------------------------------------------------------
   /**
    * @brief Read an indexed member within the converter's decompression budget.
    *
    * @details Check an archive member before using its contents as XML or JSON.
    *
    * @param aName Lowercase archive member path.
    *
    * @return Uncompressed member bytes.
    * @throws std::runtime_error If the referenced project data is invalid or unsupported.
    */
   //------------------------------------------------------------------------------
   QByteArray entry(const QString &aName)
   {
      zip_stat_t tStat;
      const zip_uint64_t tIndex = mEntries.value(aName);
      Validation::require(zip_stat_index(mZip, tIndex, 0, &tStat) == 0, "Cannot inspect project member.");
      // Charge only members that are actually used by this plate.
      Validation::require(tStat.size <= mBudget, "Selected model and settings exceed 1 GiB.");
      mBudget -= tStat.size;
      Validation::require(aName.endsWith(".model") || tStat.size <= 32 * 1024 * 1024,
                          "3MF configuration exceeds 32 MiB.");
      std::unique_ptr<zip_file_t, decltype(&zip_fclose)> tFile(zip_fopen_index(mZip, tIndex, 0), zip_fclose);
      Validation::require(bool(tFile), "Cannot read project member.");
      QByteArray tBytes(int(tStat.size), Qt::Uninitialized);
      int tOffset = 0;
      while (tOffset < tBytes.size())
      {
         zip_int64_t tSize =
             zip_fread(tFile.get(), tBytes.data() + tOffset, qMin<qint64>(1048576, tBytes.size() - tOffset));
         Validation::require(tSize > 0, "Incomplete project member.");
         tOffset += int(tSize);
         progress(6, QStringLiteral("Reading Bambu Studio / OrcaSlicer project"));
      }
      char tEnd;
      Validation::require(zip_fread(tFile.get(), &tEnd, 1) == 0 && zip_fclose(tFile.release()) == 0,
                          "Corrupt project member.");
      return tBytes;
   }

   //------------------------------------------------------------------------------
   /**
    * @brief Use explicit plate membership, never mesh coordinates, to select instances.
    *
    * @details Retain the actual plate identifier separately from its visual position.
    *
    * @param aConfig Root element of the model settings document.
    * @param aProject Project receiving extracted metadata and tool references.
    *
    * @return None.
    * @throws std::runtime_error If the referenced project data is invalid or unsupported.
    */
   //------------------------------------------------------------------------------
   void readPlates(const QDomElement &aConfig, Project &aProject)
   {
      QSet<InstanceKey> tAssigned;
      int tOrder = 0;
      for (QDomElement tPlate = aConfig.firstChildElement("plate"); !tPlate.isNull();
           tPlate = tPlate.nextSiblingElement("plate"))
      {
         ++tOrder;
         QString tId = field(tPlate, "plater_id");
         if (tId.isEmpty())
         {
            tId = field(tPlate, "plate_id");
         }
         const int tNumber = tId.isEmpty() ? tOrder : number(tId, 1);
         Validation::require(!mPlates.contains(tNumber), "Duplicate plate number.");
         QSet<InstanceKey> &tMembers = mPlates[tNumber];
         for (QDomElement tT = tPlate.firstChildElement("model_instance"); !tT.isNull();
              tT = tT.nextSiblingElement("model_instance"))
         {
            const int tObject = number(field(tT, "object_id"), 1);
            const QString tOrdinal = field(tT, "instance_id");
            const InstanceKey tKey(tObject, tOrdinal.isEmpty() ? 0 : number(tOrdinal));
            Validation::require(!tAssigned.contains(tKey),
                                "An object instance is listed more than once across plates.");
            tAssigned.insert(tKey);
            tMembers.insert(tKey);
         }
         if (tMembers.isEmpty())
         {
            continue;
         }
         QString tName = field(tPlate, "plater_name");
         if (tName.isEmpty())
         {
            tName = field(tPlate, "plate_name");
         }
         aProject.mPlateCounts.insert(tNumber, tMembers.size());
         aProject.mPlateNames.insert(tNumber, tName.simplified().left(80));
         // A generic cover image may depict an entirely different plate.
         QStringList tPaths;
         for (const QString &tKey : {QString("thumbnail_file"), QString("thumbnail_small_file")})
         {
            QString tPath = field(tPlate, tKey).replace('\\', '/').toLower();
            if (tPath.startsWith('/'))
            {
               tPath.remove(0, 1);
            }
            if (!tPath.isEmpty() && !tPath.contains("..") && !tPath.contains(':'))
            {
               tPaths.append(tPath);
            }
         }
         const QString tBase = QString("metadata/plate_%1").arg(tNumber);
         tPaths << tBase + ".png" << tBase + "_small.png" << tBase + ".jpg" << tBase + ".jpeg";
         tPaths.removeDuplicates();
         aProject.mPlateImages.insert(tNumber, tPaths);
         QString tLabel = QString("Plate %1").arg(tNumber);
         if (!tName.isEmpty())
         {
            tLabel += " — " + tName.simplified().left(80);
         }
         tLabel += QString("  (%1)").arg(tMembers.size());
         aProject.mPlates.insert(tNumber, tLabel);
      }
      // Store plate identity independently of the number of printable instances.
      aProject.mMultiplePlates = tOrder > 1;
      Validation::require(!aProject.mMultiplePlates || !aProject.mPlates.isEmpty(),
                          "Multiple plates have no usable object and instance assignments.");
   }

   //------------------------------------------------------------------------------
   /**
    * @brief Studio arranges plates across a virtual workspace.
    *
    * @details Translate an off-bed group together, preserving relative positions, Z and all linear
    *    transforms. Bring the selected plate into its own coordinate frame.
    *
    * @param aMin Running minimum XY coordinates in millimeters.
    * @param aMax Running maximum XY coordinates in millimeters.
    *
    * @return None.
    */
   //------------------------------------------------------------------------------
   void localize(const QVector3D &aMin, const QVector3D &aMax)
   {
      QVector3D tOffset;
      for (int tI = 0; tI < 2; ++tI)
      {
         if (mHasBed && (aMin[tI] < mBedMin[tI] - .01f || aMax[tI] > mBedMax[tI] + .01f))
         {
            tOffset[tI] = (mBedMin[tI] + mBedMax[tI] - aMin[tI] - aMax[tI]) * .5f;
         }
         else if (!mHasBed)
         {
            tOffset[tI] = 5.f - aMin[tI];
         }
      }
      if (tOffset.isNull())
      {
         return;
      }
      for (Reference &tItem : mItems)
      {
         QStringList tValues;
         for (int tI = 0; tI < 12; ++tI)
         {
            float tValue = tItem.mMatrix(tI % 3, tI / 3);
            if (tI >= 9)
            {
               tValue += tOffset[tI - 9];
            }
            tValues.append(QString::number(tValue, 'g', 9));
         }
         tItem.mTransform = tValues.join(' ');
      }
   }

   //------------------------------------------------------------------------------
   /**
    * @brief Find the bounds of the Studio printable area.
    *
    * @details Use the project bed information to interpret plate offsets.
    *
    * @param aSettings Parsed project settings.
    *
    * @return None.
    * @throws std::runtime_error If the referenced project data is invalid or unsupported.
    */
   //------------------------------------------------------------------------------
   void readBed(const QJsonObject &aSettings)
   {
      const QJsonArray tArea = aSettings.value("printable_area").toArray();
      bool tFirst = true;
      for (const QJsonValue &tPoint : tArea)
      {
         const QStringList tXY = tPoint.toString().split('x');
         if (tXY.size() != 2)
         {
            continue;
         }
         for (int tI = 0; tI < 2; ++tI)
         {
            float tValue = coordinate(tXY.at(tI));
            mBedMin[tI] = tFirst ? tValue : qMin(mBedMin[tI], tValue);
            mBedMax[tI] = tFirst ? tValue : qMax(mBedMax[tI], tValue);
         }
         tFirst = false;
      }
      mHasBed = mBedMax.x() > mBedMin.x() && mBedMax.y() > mBedMin.y();
   }

   //------------------------------------------------------------------------------
   /**
    * @brief Read Studio palettes in precedence order.
    *
    * @details Preserve palette order because the mesh references tools numerically.
    *
    * @param aSettings Parsed project settings.
    * @param aProject Project receiving extracted metadata and tool references.
    *
    * @return None.
    */
   //------------------------------------------------------------------------------
   void readColors(const QJsonObject &aSettings, Project &aProject)
   {
      for (const QString &tKey : {QString("extruder_colour"), QString("filament_colour")})
      {
         const QJsonArray tList = aSettings.value(tKey).toArray();
         for (int tI = 0; tI < tList.size(); ++tI)
         {
            QString tHex = tList.at(tI).toString().trimmed();
            if (tHex.size() == 9 && tHex.startsWith('#'))
            {
               tHex.truncate(7); // Studio uses #RRGGBBAA.
            }
            QColor tColor(tHex);
            if (tColor.isValid())
            {
               Palette &tPalette = tKey == "filament_colour" ? aProject.mFilamentColors : aProject.mExtruderColors;
               tPalette[tI + 1] = tColor;
               aProject.mColors[tI + 1] = tColor;
            }
         }
      }
   }

   //------------------------------------------------------------------------------
   /**
    * @brief Read global palettes, printable area and per-object overrides before mesh conversion.
    *
    * @details Collect plate membership and per-object assignments before following component
    *    references.
    *
    * @param aProject Project receiving extracted metadata and tool references.
    *
    * @return None.
    * @throws std::runtime_error If the referenced project data is invalid or unsupported.
    */
   //------------------------------------------------------------------------------
   void readSettings(Project &aProject)
   {
      if (mEntries.contains(tSettings))
      {
         const QJsonDocument tJson = QJsonDocument::fromJson(entry(tSettings));
         Validation::require(tJson.isObject(), "Invalid project_settings.config JSON.");
         const QJsonObject tSettings = tJson.object();
         for (const QString &tKey :
              QStringList{"layer_height", "filament_opacity", "filament_transmission_distance", "filament_td"})
         {
            const QJsonValue tValue = tSettings.value(tKey);
            QStringList tParts;
            for (const QJsonValue &tPart : tValue.toArray())
            {
               tParts << tPart.toVariant().toString();
            }
            aProject.mOptics.read(tKey, tValue.isArray() ? tParts.join(';') : tValue.toVariant().toString());
         }
         readBed(tSettings);
         readColors(tSettings, aProject);
      }
      aProject.mOptics.mColors = aProject.mColors;
      if (!mEntries.contains(tParts))
      {
         return;
      }
      const QByteArray tXml = entry(tParts);
      QDomDocument tDoc;
      Validation::require(!tXml.contains("<!DOCTYPE") && !tXml.contains('\0') && tDoc.setContent(tXml) &&
                              tDoc.documentElement().tagName() == "config",
                          "Invalid model_settings.config XML.");
      // Read the plate inventory before restricting conversion to a selection.
      readPlates(tDoc.documentElement(), aProject);
      for (QDomElement tNode = tDoc.documentElement().firstChildElement(); !tNode.isNull();
           tNode = tNode.nextSiblingElement())
      {
         if (tNode.tagName() != "object")
         {
            continue;
         }
         int tId = number(tNode.attribute("id"), 1);
         Validation::require(!mSettings.contains(tId), "Duplicate object settings.");
         SettingsForObject &tSettings = mSettings[tId];
         tSettings.mInfo = Info(tNode);
         for (QDomElement tPart = tNode.firstChildElement("part"); !tPart.isNull();
              tPart = tPart.nextSiblingElement("part"))
         {
            const QString tKind = tPart.attribute("subtype", "normal_part");
            if (tKind != "normal_part" && tKind != "0" && tKind != "model_part")
            {
               mUnsupported.insert(tId);
            }
            const int tPartId = number(tPart.attribute("id"));
            Validation::require(!tSettings.mParts.contains(tPartId), "Duplicate part settings.");
            tSettings.mParts.insert(tPartId, Info(tPart));
         }
      }
   }

   //------------------------------------------------------------------------------
   /**
    * @brief Detect native paint before loading Cura or standard resources.
    *
    * @details Native paint information can be more specific than an object-level color.
    *
    * @param aFile Archive member containing the current model.
    * @param aXml Root or component model bytes.
    *
    * @return True to leave a Prusa paint-only project on the native rewrite path.
    * @throws std::runtime_error If the referenced project data is invalid or unsupported.
    */
   //------------------------------------------------------------------------------
   bool useNativePaint(const QString &aFile, const QByteArray &aXml)
   {
      if (aFile == mRoot && !mProject->isStudio())
      {
         // Paint-only Prusa archives have no settings files. Preserve the native
         // rewrite path so unrelated archive members survive the round trip.
         if (mProject->mFormat == Project::Standard && aXml.contains("slic3rpe:mmu_segmentation") &&
             !aXml.contains("basematerials") && !aXml.contains("colorgroup"))
         {
            mNativePaint = true;
            return true;
         }
         if (aXml.contains("cura:extruder_nr") || aXml.contains("Ultimaker Cura") || aXml.contains("UltiMaker Cura"))
         {
            mProject->mFormat = Project::Cura;
         }
         if (mProject->mFormat == Project::Cura)
         {
            mProject->mFormatName = "UltiMaker Cura";
            curaSettings();
         }
      }
      return false;
   }

   //------------------------------------------------------------------------------
   /**
    * @brief Consume model metadata, material groups and Cura tool settings.
    *
    * @details Keep metadata parsing independent of geometry order in the archive.
    *
    * @param aReader XML stream positioned at the current start element.
    * @param aAttr Attributes of the current XML element.
    * @param aFile Archive member containing the current model.
    * @param aObject Current mesh object.
    * @param aGroups Material tables indexed by resource ID within this member.
    * @param aFormat Encoding used for leaf tool IDs.
    * @param aStandard True when standard 3MF material references apply.
    *
    * @return True if this start element belongs to the metadata or material handlers.
    * @throws std::runtime_error If the referenced project data is invalid or unsupported.
    */
   //------------------------------------------------------------------------------
   bool readMetadata(QXmlStreamReader &aReader, const QXmlStreamAttributes &aAttr, const QString &aFile,
                     Object *aObject, Groups &aGroups, PaintCodec::Format &aFormat, bool aStandard)
   {
      // Resolve units and the paint encoding before interpreting triangle assignments.
      if (aReader.name() == QLatin1String("model"))
      {
         Validation::require(aAttr.value("unit").isEmpty() || aAttr.value("unit") == QLatin1String("millimeter"),
                             "Export this project in millimeters.");
      }
      else if (aReader.name() == QLatin1String("metadata") &&
               aAttr.value("name") == QLatin1String("slic3rpe:MmPaintingVersion"))
      {
         aFormat = PaintCodec::version(aReader.readElementText());
      }
      else if (mProject->isStudio() && aFile == mRoot && aReader.name() == QLatin1String("metadata"))
      {
         readApplication(aReader, aAttr);
      }
      else if (aStandard &&
               (aReader.name() == QLatin1String("basematerials") || aReader.name() == QLatin1String("colorgroup")))
      {
         readGroup(aReader, aGroups);
      }
      // Cura numbers extruders from zero. Accept either form of its metadata key.
      else if (mProject->mFormat == Project::Cura && aObject &&
               (aReader.name() == QLatin1String("metadata") || aReader.name() == QLatin1String("setting")))
      {
         QString tKey = aAttr.value("name").toString();
         if (tKey.isEmpty())
         {
            tKey = aAttr.value("key").toString();
         }
         if (tKey == "cura:extruder_nr" || tKey == "extruder_nr")
         {
            const QString tValue =
                aAttr.hasAttribute("value") ? aAttr.value("value").toString() : aReader.readElementText().trimmed();
            const int tPosition = number(tValue, -1);
            Validation::require(tPosition < 255, "Cura extruder position exceeds 254.");
            aObject->mTool = tPosition + 1;
         }
      }
      else
      {
         return false;
      }
      return true;
   }

   //------------------------------------------------------------------------------
   /**
    * @brief Identify the Studio application while preserving OrcaSlicer precedence.
    *
    * @details Application metadata helps distinguish otherwise similar project layouts.
    *
    * @param aReader XML stream positioned at the current start element.
    * @param aAttr Attributes of the current XML element.
    *
    * @return None.
    */
   //------------------------------------------------------------------------------
   void readApplication(QXmlStreamReader &aReader, const QXmlStreamAttributes &aAttr)
   {
      if (aAttr.value("name") == QLatin1String("OrcaSlicer"))
      {
         mProject->mFormatName = "OrcaSlicer";
      }
      else if (aAttr.value("name") == QLatin1String("Application"))
      {
         const QString tApp = aReader.readElementText();
         if (tApp.contains("OrcaSlicer", Qt::CaseInsensitive))
         {
            mProject->mFormatName = "OrcaSlicer";
         }
         else if (tApp.contains("BambuStudio", Qt::CaseInsensitive) && mProject->mFormatName != "OrcaSlicer")
         {
            mProject->mFormatName = "Bambu Studio";
         }
      }
   }

   //------------------------------------------------------------------------------
   /**
    * @brief Filter build instances by plate before adding printable items.
    *
    * @details Resolve build occurrences separately from reusable object resources.
    *
    * @param aFile Archive member containing the current model.
    * @param aAttr Attributes of the current XML element.
    *
    * @return None.
    * @throws std::runtime_error If the referenced project data is invalid or unsupported.
    */
   //------------------------------------------------------------------------------
   void readItem(const QString &aFile, const QXmlStreamAttributes &aAttr)
   {
      int tId = number(aAttr.value("objectid").toString(), 1);
      // Count occurrences before filtering. Two plates can share one object.
      // A build item is identified by both its object and occurrence number.
      // Advancing only for retained instances would shift every later plate.
      const InstanceKey tKey(tId, mOccurrences[tId]++);
      if (mFilter && !mWanted.remove(tKey))
      {
         return;
      }
      Validation::require(!mUnsupported.contains(tId),
                          "The selected plate contains modifier, negative or support volumes.");
      Validation::require(aAttr.value("printable") != QLatin1String("0") &&
                              aAttr.value("printable") != QLatin1String("false"),
                          "Remove non-printable objects before converting.");
      mItems.append(Reference(aFile, aAttr));
   }

   //------------------------------------------------------------------------------
   /**
    * @brief Resolve Studio, Prusa and standard triangle colors.
    *
    * @details Carry corner properties and paint through the normalized triangle representation.
    *
    * @param aObject Current mesh object.
    * @param aAttr Attributes of the current XML element.
    * @param aGroups Material tables indexed by resource ID within this member.
    * @param aFormat Encoding used for leaf tool IDs.
    * @param aStandard True when standard 3MF material references apply.
    *
    * @return None.
    * @throws std::runtime_error If the referenced project data is invalid or unsupported.
    */
   //------------------------------------------------------------------------------
   void readTriangle(Object *aObject, const QXmlStreamAttributes &aAttr, const Groups &aGroups,
                     PaintCodec::Format aFormat, bool aStandard)
   {
      Validation::require(++mTriangles <= MeshLimits::Triangles, "More than six million triangles.");
      Triangle tTriangle;
      tTriangle.mV[0] = number(aAttr.value("v1").toString());
      tTriangle.mV[1] = number(aAttr.value("v2").toString());
      tTriangle.mV[2] = number(aAttr.value("v3").toString());
      for (int tIndex : tTriangle.mV)
      {
         Validation::require(tIndex < aObject->mPoints.size(), "Invalid triangle vertex.");
      }
      tTriangle.mPaint = aAttr.value("paint_color").toString();
      if (tTriangle.mPaint.isEmpty())
      {
         tTriangle.mPaint = convertPaint(aAttr.value("slic3rpe:mmu_segmentation").toString(), aFormat);
      }
      else
      {
         tTriangle.mPaint = convertPaint(tTriangle.mPaint, PaintCodec::Studio);
      }
      if (aStandard && tTriangle.mPaint.isEmpty() &&
          (aAttr.hasAttribute("pid") || aAttr.hasAttribute("pindex") || aAttr.hasAttribute("p1")))
      {
         tTriangle.mPaint = facePaint(aGroups, aAttr, *aObject);
      }
      if (tTriangle.mPaint.isEmpty())
      {
         aObject->mUnpainted = true;
      }
      aObject->mTriangles.append(tTriangle);
   }

   //------------------------------------------------------------------------------
   /**
    * @brief Stream triangle data.
    *
    * @details Production files may reuse IDs in different members. The resource index belongs to the
    *    current archive member. Component references may point elsewhere.
    *
    * @param aFile Archive member containing the current model.
    *
    * @return None.
    * @throws std::runtime_error If the referenced project data is invalid or unsupported.
    */
   //------------------------------------------------------------------------------
   void parse(const QString &aFile)
   {
      const QByteArray tXml = entry(aFile);
      if (useNativePaint(aFile, tXml))
      {
         return;
      }
      const bool tStandard = mProject->mFormat == Project::Standard;
      Groups tGroups;
      QXmlStreamReader tReader(tXml);
      PaintCodec::Format tFormat = PaintCodec::Legacy;
      // Keep the current object local to the model member being parsed.
      Object *tObject = nullptr;
      int tEvents = 0;
      while (!tReader.atEnd())
      {
         tReader.readNext();
         if ((++tEvents % 8192) == 0)
         {
            progress(12, QStringLiteral("Reading 3MF objects and paint"));
         }
         Validation::require(!tReader.isDTD(), "Model DTDs are unsupported.");
         if (tReader.isEndElement() && tReader.name() == QLatin1String("object"))
         {
            tObject = nullptr;
         }
         if (!tReader.isStartElement())
         {
            continue;
         }
         // Some metadata handlers consume element text and advance the stream.
         // Skip geometry dispatch for those elements to avoid using stale attributes.
         const QXmlStreamAttributes tAttr = tReader.attributes();
         if (readMetadata(tReader, tAttr, aFile, tObject, tGroups, tFormat, tStandard))
         {
            continue;
         }
         if (tReader.name() == QLatin1String("object"))
         {
            const int tId = number(tAttr.value("id").toString(), 1);
            Validation::require(!mFiles[aFile].contains(tId), "Duplicate object in model member.");
            tObject = &mFiles[aFile][tId];
            tObject->mName = tAttr.value("name").toString();
            if (tStandard && tAttr.hasAttribute("pid"))
            {
               tObject->mPid = number(tAttr.value("pid").toString(), 1);
               if (tAttr.hasAttribute("pindex"))
               {
                  tObject->mIndex = number(tAttr.value("pindex").toString());
               }
               tObject->mTool = material(tGroups, tObject->mPid, tObject->mIndex);
            }
         }
         else if (tReader.name() == QLatin1String("item") && aFile == mRoot)
         {
            readItem(aFile, tAttr);
         }
         else if (tObject && tReader.name() == QLatin1String("component"))
         {
            tObject->mChildren.append(Reference(aFile, tAttr));
         }
         else if (tObject && tReader.name() == QLatin1String("vertex"))
         {
            Validation::require(++mVertices <= MeshLimits::Vertices, "Too many vertices.");
            tObject->mPoints.append(QVector3D(coordinate(tAttr.value("x").toString()),
                                              coordinate(tAttr.value("y").toString()),
                                              coordinate(tAttr.value("z").toString())));
         }
         else if (tObject && tReader.name() == QLatin1String("triangle"))
         {
            readTriangle(tObject, tAttr, tGroups, tFormat, tStandard);
         }
      }
      Validation::require(!tReader.hasError(), "Malformed 3MF model XML.");
   }

   //------------------------------------------------------------------------------
   /**
    * @brief Resolve a component, parsing its model member on first use.
    *
    * @details Resolve both the member and its local object ID before accessing a definition.
    *
    * @param aRef Object reference including its model member and local ID.
    *
    * @return Object owned by the converter's per-file resource table.
    * @throws std::runtime_error If the referenced project data is invalid or unsupported.
    */
   //------------------------------------------------------------------------------
   const Object &object(const Reference &aRef)
   {
      if (!mFiles.contains(aRef.mFile))
      {
         Validation::require(mEntries.contains(aRef.mFile), "Missing component file in selected plate.");
         parse(aRef.mFile);
      }
      QMap<QString, QMap<int, Object>>::const_iterator tFile = mFiles.constFind(aRef.mFile);
      Validation::require(tFile != mFiles.constEnd() && tFile->contains(aRef.mId),
                          "Missing component file or object in 3MF project.");
      return tFile->constFind(aRef.mId).value();
   }

   //------------------------------------------------------------------------------
   /**
    * @brief Flatten nested components while accumulating transforms and tool inheritance.
    *
    * @details Compose nested transforms as each component is reached and guard against recursive
    *    references.
    *
    * @param aRef Object reference including its model member and local ID.
    * @param aMatrix Transform inherited from the parent component.
    * @param aTool Inherited source tool.
    * @param aSettings Settings for the enclosing build object.
    * @param aMatched Part IDs resolved during traversal.
    * @param aVolumes Receives printable mesh volumes in traversal order.
    * @param aDepth Current recursion depth, starting at zero.
    *
    * @return None.
    * @throws std::runtime_error If the referenced project data is invalid or unsupported.
    */
   //------------------------------------------------------------------------------
   void collect(const Reference &aRef, const QMatrix4x4 &aMatrix, int aTool, const SettingsForObject &aSettings,
                QSet<int> &aMatched, QVector<Volume> &aVolumes, int aDepth)
   {
      Validation::require(aDepth < 64 && ++mVisits < 100000, "Invalid or excessive component tree.");
      const Object &tMesh = object(aRef);
      Info tInfo;
      if (aDepth || tMesh.mChildren.isEmpty())
      {
         int tId = aRef.mId;
         if (!aDepth && aSettings.mParts.size() == 1)
         {
            tId = aSettings.mParts.firstKey();
         }
         if (aSettings.mParts.contains(tId))
         {
            tInfo = aSettings.mParts.value(tId);
            aMatched.insert(tId);
         }
      }
      // Let more specific object metadata override the inherited tool.
      int tTool = tInfo.mTool ? tInfo.mTool : (tMesh.mTool ? tMesh.mTool : aTool);
      if (tMesh.mTool)
      {
         mProject->mObjectTools.insert(tMesh.mTool);
      }
      if (!tMesh.mChildren.isEmpty())
      {
         Validation::require(tMesh.mTriangles.isEmpty(), "Mixed components and mesh in one object.");
         for (const Reference &tChild : tMesh.mChildren)
         {
            collect(tChild, aMatrix * tChild.mMatrix, tTool, aSettings, aMatched, aVolumes, aDepth + 1);
         }
         return;
      }
      // Validate the mesh before adding its triangle range to the output.
      Validation::require(!tMesh.mTriangles.isEmpty(), "Missing printable mesh.");
      if (!tTool && !tMesh.mUnpainted)
      {
         tTool = tMesh.mFirstPaint;
      }
      if (!tTool)
      {
         // Do not borrow a material from another object for uncolored faces.
         if (!mUnknown)
         {
            mUnknown = ++mNextTool;
         }
         tTool = mUnknown;
      }
      mWritten += tMesh.mTriangles.size();
      mPoints += tMesh.mPoints.size();
      Validation::require(mWritten <= MeshLimits::Triangles && mPoints <= MeshLimits::Vertices,
                          "Expanded 3MF project is too large.");
      for (const Triangle &tTriangle : tMesh.mTriangles)
      {
         mPaint += tTriangle.mPaint.size();
      }
      Validation::require(mPaint <= 128 * 1024 * 1024, "Expanded triangle paint exceeds 128 MiB.");
      aVolumes.append(Volume{&tMesh, aMatrix, tInfo.mName.isEmpty() ? tMesh.mName : tInfo.mName, tTool});
   }

   //------------------------------------------------------------------------------
   /**
    * @brief Transform vertices and accumulate multi-plate bounds.
    *
    * @details Vertex coordinates must use the same frame as the associated triangle indices.
    *
    * @param aModel Stream writing the converted model XML.
    * @param aVolumes Mesh volumes in output order.
    * @param aItem Current build instance.
    * @param aMin Running minimum XY coordinates in millimeters.
    * @param aMax Running maximum XY coordinates in millimeters.
    * @param aFirstPoint True until the first world-space point initializes both bounds.
    *
    * @return None.
    */
   //------------------------------------------------------------------------------
   void writeVertices(QXmlStreamWriter &aModel, const QVector<Volume> &aVolumes, const Reference &aItem,
                      QVector3D &aMin, QVector3D &aMax, bool &aFirstPoint)
   {
      int tOffset = 0;
      for (const Volume &tVolume : aVolumes)
      {
         for (const QVector3D &tPoint : tVolume.mMesh->mPoints)
         {
            if ((++tOffset % 8192) == 0)
            {
               progress(24, QStringLiteral("Positioning components"));
            }
            const QVector3D tPos = tVolume.mMatrix.map(tPoint);
            if (mProject->mMultiplePlates)
            {
               const QVector3D tWorld = aItem.mMatrix.map(tPos);
               for (int tI = 0; tI < 2; ++tI)
               {
                  aMin[tI] = aFirstPoint ? tWorld[tI] : qMin(aMin[tI], tWorld[tI]);
                  aMax[tI] = aFirstPoint ? tWorld[tI] : qMax(aMax[tI], tWorld[tI]);
               }
               aFirstPoint = false;
            }
            aModel.writeEmptyElement("vertex");
            aModel.writeAttribute("x", QString::number(tPos.x(), 'g', 9));
            aModel.writeAttribute("y", QString::number(tPos.y(), 'g', 9));
            aModel.writeAttribute("z", QString::number(tPos.z(), 'g', 9));
         }
      }
   }

   //------------------------------------------------------------------------------
   /**
    * @brief Write volume ranges and triangle indices in the same order.
    *
    * @details Keep the triangle order aligned with the volume ranges recorded in the model
    *    configuration.
    *
    * @param aModel Stream writing the converted model XML.
    * @param aParts Writer for volume ranges and tool settings.
    * @param aVolumes Mesh volumes in output order.
    *
    * @return None.
    */
   //------------------------------------------------------------------------------
   void writeTriangles(QXmlStreamWriter &aModel, QXmlStreamWriter &aParts, const QVector<Volume> &aVolumes)
   {
      int tFirst = 0;
      int tOffset = 0;
      for (const Volume &tVolume : aVolumes)
      {
         aParts.writeStartElement("volume");
         aParts.writeAttribute("firstid", QString::number(tFirst));
         aParts.writeAttribute("lastid", QString::number(tFirst + tVolume.mMesh->mTriangles.size() - 1));
         metadata(aParts, "volume", "name",
                  tVolume.mName.isEmpty() ? QString("Part %1").arg(tFirst + 1) : tVolume.mName);
         metadata(aParts, "volume", "volume_type", "ModelPart");
         metadata(aParts, "volume", "extruder", QString::number(tVolume.mTool));
         aParts.writeEndElement();
         for (const Triangle &tTriangle : tVolume.mMesh->mTriangles)
         {
            if ((++tFirst % 8192) == 0)
            {
               progress(32, QStringLiteral("Converting triangle paint"));
            }
            aModel.writeEmptyElement("triangle");
            aModel.writeAttribute("v1", QString::number(tOffset + tTriangle.mV[0]));
            aModel.writeAttribute("v2", QString::number(tOffset + tTriangle.mV[1]));
            aModel.writeAttribute("v3", QString::number(tOffset + tTriangle.mV[2]));
            if (!tTriangle.mPaint.isEmpty())
            {
               aModel.writeAttribute("slic3rpe:mmu_segmentation", tTriangle.mPaint);
            }
         }
         tOffset += tVolume.mMesh->mPoints.size();
      }
   }

   //------------------------------------------------------------------------------
   /**
    * @brief Bake component transforms once.
    *
    * @details Keep the build transform on each instance. Triangle order and subdivision strings must
    *    stay aligned with part edits. Build mesh and volume tables together so each saved tool
    *    assignment covers the intended triangles.
    *
    * @param aProject Project receiving extracted metadata and tool references.
    *
    * @return None.
    * @throws std::runtime_error If the referenced project data is invalid or unsupported.
    */
   //------------------------------------------------------------------------------
   void assemble(Project &aProject)
   {
      QXmlStreamWriter tModel(&aProject.mConvertedModel), tParts(&aProject.mConvertedParts);
      tModel.writeStartDocument();
      tModel.writeStartElement("model");
      tModel.writeDefaultNamespace("http://schemas.microsoft.com/3dmanufacturing/core/2015/02");
      tModel.writeNamespace("http://schemas.slic3r.org/3mf/2017/06", "slic3rpe");
      tModel.writeAttribute("unit", "millimeter");
      for (const QString &tKey : {QString("slic3rpe:Version3mf"), QString("slic3rpe:MmPaintingVersion")})
      {
         tModel.writeStartElement("metadata");
         tModel.writeAttribute("name", tKey);
         tModel.writeCharacters(mExtendedPaint && tKey.endsWith("MmPaintingVersion") ? "2" : "1");
         tModel.writeEndElement();
      }
      // Begin the resource section before writing any build references.
      tModel.writeStartElement("resources");
      tParts.writeStartElement("config");
      int tId = 0;
      QVector3D tMin, tMax;
      bool tFirstPoint = true;
      for (const Reference &tItem : mItems)
      {
         const SettingsForObject tOptions = mSettings.value(tItem.mId);
         QVector<Volume> tVolumes;
         QSet<int> tMatched;
         if (tOptions.mInfo.mTool)
         {
            aProject.mObjectTools.insert(tOptions.mInfo.mTool);
         }
         const int tDefault = aProject.mFormat == Project::Standard ? 0 : 1;
         collect(tItem, QMatrix4x4(), tOptions.mInfo.mTool ? tOptions.mInfo.mTool : tDefault, tOptions, tMatched,
                 tVolumes, 0);
         Validation::require(tMatched.size() == tOptions.mParts.size(),
                             "Cannot resolve the object's part assignments.");
         const QString tNumber = QString::number(++tId);
         tParts.writeStartElement("object");
         tParts.writeAttribute("id", tNumber);
         tParts.writeAttribute("instances_count", "1");
         QString tName = tOptions.mInfo.mName.isEmpty() ? object(tItem).mName : tOptions.mInfo.mName;
         metadata(tParts, "object", "name", tName.isEmpty() ? "Object " + tNumber : tName);
         tModel.writeStartElement("object");
         tModel.writeAttribute("id", tNumber);
         tModel.writeAttribute("type", "model");
         tModel.writeStartElement("mesh");
         tModel.writeStartElement("vertices");
         writeVertices(tModel, tVolumes, tItem, tMin, tMax, tFirstPoint);
         tModel.writeEndElement();
         tModel.writeStartElement("triangles");
         writeTriangles(tModel, tParts, tVolumes);
         tModel.writeEndElement(); // triangles
         tModel.writeEndElement(); // mesh
         tModel.writeEndElement(); // object
         tParts.writeEndElement();
      }
      tParts.writeEndDocument();
      tModel.writeEndElement();
      if (aProject.mMultiplePlates)
      {
         localize(tMin, tMax);
      }
      tModel.writeStartElement("build");
      tId = 0;
      for (const Reference &tItem : mItems)
      {
         tModel.writeEmptyElement("item");
         tModel.writeAttribute("objectid", QString::number(++tId));
         if (!tItem.mTransform.isEmpty())
         {
            tModel.writeAttribute("transform", tItem.mTransform);
         }
      }
      tModel.writeEndDocument();
      // External component files are parsed lazily during collect(). They can
      // introduce a tool above 16 after the initial version tag was written.
      if (mExtendedPaint)
      {
         const QByteArray tTag = "name=\"slic3rpe:MmPaintingVersion\">";
         const int tOffset = aProject.mConvertedModel.indexOf(tTag);
         Validation::require(tOffset >= 0, "Missing paint version in converted model.");
         aProject.mConvertedModel[tOffset + tTag.size()] = '2';
      }
      Validation::require(!tModel.hasError() && !tParts.hasError(), "Cannot prepare PrusaSlicer geometry.");
   }

   //------------------------------------------------------------------------------
   /**
    * @brief Resolve the package relationship to the root mesh.
    *
    * @details Resolve the model entry point from the package relationships.
    *
    * @param None.
    *
    * @return None.
    * @throws std::runtime_error If the referenced project data is invalid or unsupported.
    */
   //------------------------------------------------------------------------------
   void findRoot()
   {
      QXmlStreamReader tRels(entry("_rels/.rels"));
      while (!tRels.atEnd())
      {
         tRels.readNext();
         Validation::require(!tRels.isDTD(), "Unsupported relationship DTD.");
         if (tRels.isStartElement() && tRels.name() == QLatin1String("Relationship") &&
             tRels.attributes().value("Type").toString().endsWith("/3dmodel"))
         {
            QString tPath = tRels.attributes().value("Target").toString().toLower();
            if (tPath.startsWith('/'))
            {
               tPath.remove(0, 1);
            }
            Validation::require(tPath.endsWith(".model") && !tPath.contains(':') && !tPath.contains(".."),
                                "Invalid model relationship.");
            mRoot = tPath;
         }
      }
   }

   //------------------------------------------------------------------------------
   /**
    * @brief Identify the slicer and validate entries before conversion.
    *
    * @details Prepare the conversion state before extracting the selected model.
    *
    * @param aProject Project receiving extracted metadata and tool references.
    * @param aStudio True when Studio settings were detected in the archive.
    *
    * @return None.
    * @throws std::runtime_error If the referenced project data is invalid or unsupported.
    */
   //------------------------------------------------------------------------------
   void initialize(Project &aProject, bool aStudio)
   {
      mProject = &aProject;
      aProject.mFormat = aStudio ? Project::Studio : Project::Standard;
      aProject.mFormatName = aStudio ? "Bambu Studio / OrcaSlicer" : "Standard 3MF";
      if (!aStudio)
      {
         for (const QString &tPath : mEntries.keys())
         {
            if (tPath.startsWith("cura/"))
            {
               aProject.mFormat = Project::Cura;
            }
         }
      }
      for (QMap<QString, zip_uint64_t>::const_iterator tI = mEntries.constBegin(); tI != mEntries.constEnd(); ++tI)
      {
         Validation::require(!tI.key().endsWith(".gcode") && !tI.key().startsWith("_xmlsignatures/"),
                             "Use an unsigned, unsliced project.");
      }
      if (aStudio)
      {
         readSettings(aProject);
      }
   }

public:
   //------------------------------------------------------------------------------
   /**
    * @brief Reuse the 3MF writer and paint codec for OBJ meshes already in memory.
    *
    * @details Convert Wavefront geometry through the same normalized representation used for other
    *    imported meshes.
    *
    * @param aPath Source OBJ filename.
    * @param aProject Destination project.
    *
    * @return None.
    */
   //------------------------------------------------------------------------------
   void convertObj(const QString &aPath, Project &aProject)
   {
      mProject = &aProject;
      QVector<ObjMesh> tMeshes = parseObj(aPath, aProject, mProgress);
      int tId = 0;
      for (ObjMesh &tMesh : tMeshes)
      {
         Object &tObject = tMesh.mObject;
         tObject.mTool = tMesh.mTools.first()[0];
         for (int tI = 0; tI < tObject.mTriangles.size(); ++tI)
         {
            const ObjTools &tIds = tMesh.mTools.at(tI);
            if (tIds[0] != tObject.mTool || tIds[1] != tObject.mTool || tIds[2] != tObject.mTool)
            {
               tObject.mTriangles[tI].mPaint = cornerPaint(tIds[0], tIds[1], tIds[2]);
            }
         }
         QXmlStreamAttributes tAttributes;
         tAttributes.append("objectid", QString::number(++tId));
         mItems.append(Reference(mRoot, tAttributes));
         mFiles[mRoot].insert(tId, tObject);
      }
      if (aProject.mVertexColors)
      {
         aProject.mImportNote += " Gradients use four paint regions per triangle.";
      }
      tMeshes.clear();
      assemble(aProject);
   }

   //------------------------------------------------------------------------------
   /**
    * @brief Bind the borrowed archive and progress sink for one conversion.
    *
    * @details The converter retains the archive context for resolving external references.
    *
    * @param aZip Borrowed archive handle that remains open for this operation.
    * @param aProgress Optional progress receiver.
    *
    * @return No value is returned by a constructor.
    */
   //------------------------------------------------------------------------------
   Converter(zip_t *aZip, LoadProgress *aProgress) : mZip(aZip), mProgress(aProgress)
   {
   }

   //------------------------------------------------------------------------------
   /**
    * @brief Discover plates or assemble the requested plate for export.
    *
    * @details A plate inventory can be returned before any selected geometry is assembled.
    *
    * @param aProject Project receiving extracted metadata and tool references.
    * @param aPlate Build plate ID, negative for discovery or zero for the default.
    *
    * @return True when conversion handled the file, false for the native reader.
    * @throws std::runtime_error If the referenced project data is invalid or unsupported.
    */
   //------------------------------------------------------------------------------
   bool read(Project &aProject, int aPlate)
   {
      for (zip_int64_t tI = 0; tI < zip_get_num_entries(mZip, 0); ++tI)
      {
         zip_stat_t tStat;
         Validation::require(zip_stat_index(mZip, tI, 0, &tStat) == 0, "Cannot inspect archive.");
         const QString tName = QString::fromUtf8(tStat.name).toLower();
         Validation::require(!mEntries.contains(tName), "Duplicate file in 3MF.");
         mEntries.insert(tName, tI);
      }
      const bool tStudio = mEntries.contains(tSettings) || mEntries.contains(tParts);
      // Distinguish native Prusa content from alternate slicer formats.
      if (!tStudio &&
          (mEntries.contains("metadata/slic3r_pe_model.config") || mEntries.contains("metadata/slic3r_pe.config") ||
           mEntries.contains("metadata/prusa_slicer_full_spectrum.json")))
      {
         return false;
      }
      if (!tStudio && !mEntries.contains(mRoot) && mEntries.contains("_rels/.rels"))
      {
         findRoot();
      }
      if (!tStudio && !mEntries.contains(mRoot))
      {
         return false;
      }
      Validation::require(mEntries.contains(mRoot) && !mEntries.contains("metadata/slic3r_pe_model.config"),
                          "Missing or ambiguous project model.");
      initialize(aProject, tStudio);
      if (aPlate < 0 && aProject.needsPlate())
      {
         return true;
      }
      // Stop at the inventory when the caller still needs to select a plate.
      if (!aProject.mPlates.isEmpty())
      {
         aProject.mPlate = aPlate > 0 ? aPlate : aProject.mPlates.firstKey();
         Validation::require(aProject.mPlates.contains(aProject.mPlate), "This plate is missing or empty.");
         mWanted = mPlates.value(aProject.mPlate);
         mFilter = true;
      }
      parse(mRoot);
      if (mNativePaint)
      {
         aProject.mFormat = Project::Prusa;
         aProject.mFormatName = "PrusaSlicer";
         return false;
      }
      Validation::require(mWanted.isEmpty(), "Selected plate refers to a missing build instance.");
      Validation::require(!mItems.isEmpty(), "Missing 3MF build items.");
      assemble(aProject);
      return true;
   }
};
} // namespace

//------------------------------------------------------------------------------
/**
 * @brief Normalize a Wavefront file and its local materials into Prusa volumes.
 *
 * @details Build the same intermediate surface used by other conversions after reading the companion
 *    files.
 *
 * @param aPath Path to the OBJ file.
 * @param aProject Receives source colors and normalized geometry.
 * @param aProgress Optional progress receiver.
 *
 * @return None.
 * @throws std::runtime_error If the mesh cannot be converted.
 */
//------------------------------------------------------------------------------
void readObj(const QString &aPath, Project &aProject, LoadProgress *aProgress)
{
   Converter(nullptr, aProgress).convertObj(aPath, aProject);
}

//------------------------------------------------------------------------------
/**
 * @brief Recognize a convertible project or defer native Prusa processing to the caller.
 *
 * @details Return control to the native reader when this archive does not require conversion.
 *
 * @param aZip Open 3MF archive.
 * @param aProject Receives format, plate information and any converted geometry.
 * @param aProgress Optional progress receiver.
 * @param aPlate Negative to request a plate list, zero for the default or a positive plate ID.
 *
 * @return True for an imported model or plate inventory, false to continue native processing.
 * @throws std::runtime_error A recognized package has invalid geometry, metadata or plate references.
 */
//------------------------------------------------------------------------------
bool read(zip_t *aZip, Project &aProject, LoadProgress *aProgress, int aPlate)
{
   return Converter(aZip, aProgress).read(aProject, aPlate);
}

} // namespace StudioImport
} // namespace ColorMapper

// UNCLASSIFIED
