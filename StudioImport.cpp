#include "ColorMix.h"
#include "PaintCodec.h"
#include <algorithm>
#include "StudioImport.h"
#include "PrinterTarget.h"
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

namespace
{
const QString Root = "3d/3dmodel.model";
const QString Settings = "metadata/project_settings.config";
const QString Parts = "metadata/model_settings.config";
const int Limit = 3000000;

void check(bool aValid, const char *aMessage)
{
  if (!aValid)
    throw std::runtime_error(aMessage);
}

int number(const QString &aValue, int aMinimum = 0)
{
  bool tOk = false;
  int tValue = aValue.toInt(&tOk);
  check(tOk && tValue >= aMinimum, "Invalid object, filament or vertex number.");
  return tValue;
}

float coordinate(const QString &aValue)
{
  bool tOk = false;
  float tValue = aValue.toFloat(&tOk);
  check(tOk && std::isfinite(tValue) && std::abs(tValue) < 1e9, "Invalid coordinate or transform.");
  return tValue;
}

using InstanceKey = QPair<int,int>;

QString field(const QDomElement &aElement, const QString &aKey)
{
  for (QDomElement t = aElement.firstChildElement("metadata"); !t.isNull();
       t = t.nextSiblingElement("metadata"))
    if (t.attribute("key") == aKey)
      return t.attribute("value").trimmed();
  return aElement.attribute(aKey).trimmed();
}

struct Reference
{
  QString file;
  int id;
  QMatrix4x4 matrix;
  QString transform;
  Reference(const QString &aFile, const QXmlStreamAttributes &aAttr)
      : file(aFile), id(number(aAttr.value("objectid").toString(), 1)),
        transform(aAttr.value("transform").toString().simplified())
  {
    // Resolve production extension paths inside the archive only.
    for (const QXmlStreamAttribute &tAttr : aAttr)
      if (tAttr.name() == QLatin1String("path"))
      {
        QString tPath = tAttr.value().toString().toLower();
        check(!tPath.contains(':') && !tPath.contains('\\'), "Unsupported component path.");
        if (tPath.startsWith('/'))
          tPath.remove(0,1);
        else
          tPath.prepend(aFile.left(aFile.lastIndexOf('/')+1));
        file = QDir::cleanPath(tPath);
        check(!file.startsWith("../") && file.endsWith(".model"), "Invalid component reference.");
      }
    if (!transform.isEmpty())
    {
      const QStringList tValues = transform.split(' ');
      check(tValues.size() == 12, "Invalid 3MF transform.");
      for (int i = 0; i < 12; ++i)
        matrix(i%3,i/3) = coordinate(tValues.at(i));
    }
  }
};

struct Triangle
{
  int v[3];
  QString paint;
};
struct Object
{
  int pid = 0, index = 0, tool = 0, firstPaint = 0;
  bool unpainted = false;
  QString name;
  QVector<QVector3D> points;
  QVector<Triangle> triangles;
  QVector<Reference> children;
};
struct Info
{
  QString name;
  int tool = 0;
  explicit Info(QDomElement aNode = QDomElement())
  {
    for (QDomElement t = aNode.firstChildElement("metadata"); !t.isNull();
         t = t.nextSiblingElement("metadata"))
    {
      if (t.attribute("key") == "name")
        name = t.attribute("value");
      if (t.attribute("key") == "extruder")
        tool = number(t.attribute("value"));
    }
  }
};
struct SettingsForObject
{
  Info info;
  QMap<int,Info> parts;
};
struct Volume
{
  const Object *mesh;
  QMatrix4x4 matrix;
  QString name;
  int tool;
};

void metadata(QXmlStreamWriter &aWriter, const QString &aType, const QString &aKey,
              const QString &aValue)
{
  aWriter.writeEmptyElement("metadata");
  aWriter.writeAttribute("type",aType);
  aWriter.writeAttribute("key",aKey);
  aWriter.writeAttribute("value",aValue);
}

class Converter
{
  zip_t *mZip;
  LoadProgress *mProgress;
  QMap<QString,zip_uint64_t> mEntries;
  QMap<QString,QMap<int,Object>> mFiles;
  QMap<int,SettingsForObject> mSettings;
  QVector<Reference> mItems;
  QMap<int,QSet<InstanceKey>> mPlates;
  QSet<InstanceKey> mWanted;
  QMap<int,int> mOccurrences;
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
  QString mRoot = Root;
  bool mNativePaint = false;

  /** Standard property indices start at zero and are local to a resource.
   * Keep separate entries even when two materials share a display color. */
  using Groups = QMap<int,QVector<int>>;

  int material(const Groups &aGroups, int aPid, int aIndex) const
  {
    const Groups::const_iterator tGroup = aGroups.constFind(aPid);
    check(tGroup != aGroups.constEnd(),"Unsupported or missing 3MF material resource. Use base materials or color groups.");
    check(aIndex >= 0 && aIndex < tGroup->size(),"3MF material index out of range.");
    return tGroup->at(aIndex);
  }

  void readGroup(QXmlStreamReader &aReader, Groups &aGroups)
  {
    const bool tBase = aReader.name() == QLatin1String("basematerials");
    const int tPid = number(aReader.attributes().value("id").toString(),1);
    check(!aGroups.contains(tPid),"Duplicate 3MF material group.");
    QVector<int> &tSlots = aGroups[tPid];
    while (aReader.readNextStartElement())
    {
      if (aReader.name() == QLatin1String(tBase ? "base" : "color"))
      {
        QString tHex = aReader.attributes().value(tBase ? "displaycolor" : "color").toString().trimmed();
        check(tHex.startsWith('#') && (tHex.size()==7 || tHex.size()==9) &&
              QColor(tHex).isValid(),"Invalid 3MF display color.");
        check(++mNextTool <= Project::MaxDestinations,"More than 255 material entries. Reduce the palette first.");
        mProject->colors[mNextTool] = QColor(tHex.left(7));
        tSlots.append(mNextTool);
      }
      aReader.skipCurrentElement();
    }
  }

  /** Convert flat properties exactly. For interpolated vertex colors use
   * one corner region per vertex and the majority color at the center.
   * With three different colors the first vertex breaks the tie. */
  QString facePaint(const Groups &aGroups, const QXmlStreamAttributes &aAttr, Object &aObject)
  {
    const int tPid = aAttr.hasAttribute("pid") ? number(aAttr.value("pid").toString(),1) : aObject.pid;
    const int tIndex = aAttr.hasAttribute("p1") ? number(aAttr.value("p1").toString()) :
        aAttr.hasAttribute("pindex") ? number(aAttr.value("pindex").toString()) : aObject.index;
    const int tA = material(aGroups,tPid,tIndex);
    const int tB = aAttr.hasAttribute("p2") ? material(aGroups,tPid,number(aAttr.value("p2").toString())) : tA;
    const int tC = aAttr.hasAttribute("p3") ? material(aGroups,tPid,number(aAttr.value("p3").toString())) : tA;
    if (!aObject.firstPaint)
      aObject.firstPaint = tA;
    QString tPaint;
    if (tA != tB || tB != tC)
    {
      mProject->vertexColors = true;
      tPaint += '3';
      PaintCodec::append(tPaint,tB == tC ? tB : tA,mExtendedPaint);
      PaintCodec::append(tPaint,tC,mExtendedPaint);
      PaintCodec::append(tPaint,tB,mExtendedPaint);
    }
    PaintCodec::append(tPaint,tA,mExtendedPaint);
    std::reverse(tPaint.begin(),tPaint.end());
    return tPaint;
  }

  /** Cura stores zero-based extruder positions. Only use colors explicitly
   * embedded in this archive, never guess from a local profile name. */
  void curaSettings()
  {
    QMap<QString,QColor> tMaterials;
    QMap<QString,QColor> tXmlMaterials;
    QMap<int,QString> tProfiles;
    for (const QString &tPath : mEntries.keys())
    {
      if (!tPath.startsWith("cura/"))
        continue;
      if (tPath.endsWith(".fdm_material"))
      {
        QXmlStreamReader tXml(entry(tPath));
        while (!tXml.atEnd())
        {
          tXml.readNext();
          check(!tXml.isDTD(),"Unsupported Cura material DTD.");
          if (tXml.isStartElement() && tXml.name() == QLatin1String("color_code"))
          {
            const QColor tColor(tXml.readElementText().trimmed());
            if (tColor.isValid())
            {
              // Cura writes both NAME.fdm_material and NAME.xml.fdm_material.
              // Keep exact stems first, including material IDs containing dots.
              const QString tStem = QFileInfo(tPath).completeBaseName();
              tMaterials[tStem] = tColor;
              if (tStem.endsWith(".xml"))
                tXmlMaterials[tStem.left(tStem.size()-4)] = tColor;
            }
          }
        }
      }
      else if (tPath.endsWith(".extruder.cfg") || tPath.endsWith(".inst.cfg"))
      {
        QMap<QString,QString> tFields;
        QString tSection;
        const QStringList tLines = QString::fromUtf8(entry(tPath)).split('\n');
        for (const QString &tLine : tLines)
        {
          const QString tText = tLine.trimmed();
          const int tEq = tText.indexOf('=');
          if (tText.startsWith('[') && tText.endsWith(']'))
            tSection = tText.mid(1,tText.size()-2);
          else if (tEq > 0)
            tFields[tSection+"/"+tText.left(tEq).trimmed()] = tText.mid(tEq+1).trimmed();
        }
        bool tOk = false;
        const int tPosition = tFields.value("metadata/position").toInt(&tOk);
        if (!tOk || tPosition < 0 || tPosition >= 255)
          continue;
        const int tTool = tPosition + 1;
        if (tFields.contains("containers/4"))
          tProfiles[tTool] = tFields.value("containers/4").toLower();
        for (const QString &tKey : {QString("metadata/color_code"),QString("values/material_color"),
                                    QString("values/material_color_code"),QString("values/color_code")})
        {
          const QColor tColor(tFields.value(tKey));
          if (tColor.isValid())
            mProject->colors[tTool] = tColor;
        }
      }
    }
    for (int tTool : tProfiles.keys())
    {
      const QString tId = tProfiles.value(tTool);
      const QColor tColor = tMaterials.value(tId,tXmlMaterials.value(tId));
      if (!mProject->colors.contains(tTool) && tColor.isValid())
        mProject->colors[tTool] = tColor;
    }
  }

  /** Convert Studio continuation digits before assembling a Prusa model.
   * Never treat Studio's EC (T17) as a Prusa version 2 prefix. */
  QString convertPaint(const QString &aPaint, PaintCodec::Format aFormat)
  {
    if (!aPaint.contains(QLatin1String("EC"),Qt::CaseInsensitive) &&
        !aPaint.contains(QLatin1String("FC"),Qt::CaseInsensitive))
      return aPaint;
    QString tResult;
    int tCursor = aPaint.size();
    while (tCursor)
    {
      const int tCode = PaintCodec::digit(aPaint,tCursor);
      if (tCode & 3)
        tResult += aPaint.at(tCursor);
      else
        PaintCodec::append(tResult,PaintCodec::leaf(tCode,aPaint,tCursor,aFormat),mExtendedPaint);
    }
    std::reverse(tResult.begin(),tResult.end());
    return tResult;
  }
  quint64 mBudget = 1024ULL*1024*1024;

  void progress(int aValue, const QString &aStage)
  {
    if (mProgress)
      mProgress->report(aValue,aStage);
  }

  QByteArray entry(const QString &aName)
  {
    zip_stat_t tStat;
    const zip_uint64_t tIndex = mEntries.value(aName);
    check(zip_stat_index(mZip,tIndex,0,&tStat) == 0, "Cannot inspect project member.");
    // Charge only members that are actually used by this plate.
    check(tStat.size <= mBudget,"Selected model and settings exceed 1 GiB.");
    mBudget -= tStat.size;
    check(aName.endsWith(".model") || tStat.size <= 32*1024*1024,
          "3MF configuration exceeds 32 MiB.");
    std::unique_ptr<zip_file_t,decltype(&zip_fclose)> tFile(
        zip_fopen_index(mZip,tIndex,0),zip_fclose);
    check(bool(tFile), "Cannot read project member.");
    QByteArray tBytes(int(tStat.size),Qt::Uninitialized);
    int tOffset = 0;
    while (tOffset < tBytes.size())
    {
      zip_int64_t tSize = zip_fread(tFile.get(),tBytes.data()+tOffset,
                                   qMin<qint64>(1048576,tBytes.size()-tOffset));
      check(tSize > 0, "Incomplete project member.");
      tOffset += int(tSize);
      progress(6,QStringLiteral("Reading Bambu Studio / OrcaSlicer project"));
    }
    char tEnd;
    check(zip_fread(tFile.get(), &tEnd, 1) == 0 && zip_fclose(tFile.release()) == 0,
          "Corrupt project member.");
    return tBytes;
  }

  /** Use explicit plate membership, never mesh coordinates, to select instances. */
  void readPlates(const QDomElement &aConfig, Project &aProject)
  {
    QSet<InstanceKey> tAssigned;
    int tOrder = 0;
    for (QDomElement tPlate = aConfig.firstChildElement("plate"); !tPlate.isNull();
         tPlate = tPlate.nextSiblingElement("plate"))
    {
      ++tOrder;
      QString tId = field(tPlate,"plater_id");
      if (tId.isEmpty())
        tId = field(tPlate,"plate_id");
      const int tNumber = tId.isEmpty() ? tOrder : number(tId,1);
      check(!mPlates.contains(tNumber),"Duplicate plate number.");
      QSet<InstanceKey> &tMembers = mPlates[tNumber];
      for (QDomElement t = tPlate.firstChildElement("model_instance"); !t.isNull();
           t = t.nextSiblingElement("model_instance"))
      {
        const int tObject = number(field(t,"object_id"),1);
        const QString tOrdinal = field(t,"instance_id");
        const InstanceKey tKey(tObject,tOrdinal.isEmpty() ? 0 : number(tOrdinal));
        check(!tAssigned.contains(tKey),"An object instance is listed more than once across plates.");
        tAssigned.insert(tKey);
        tMembers.insert(tKey);
      }
      if (tMembers.isEmpty())
        continue;
      QString tName = field(tPlate,"plater_name");
      if (tName.isEmpty())
        tName = field(tPlate,"plate_name");
      aProject.plateCounts.insert(tNumber,tMembers.size());
      aProject.plateNames.insert(tNumber,tName.simplified().left(80));
      // A generic cover image may depict an entirely different plate.
      QStringList tPaths;
      for (const QString &tKey : {QString("thumbnail_file"), QString("thumbnail_small_file")})
      {
        QString tPath = field(tPlate,tKey).replace('\\','/').toLower();
        if (tPath.startsWith('/'))
          tPath.remove(0,1);
        if (!tPath.isEmpty() && !tPath.contains("..") && !tPath.contains(':'))
          tPaths.append(tPath);
      }
      const QString tBase = QString("metadata/plate_%1").arg(tNumber);
      tPaths << tBase+".png" << tBase+"_small.png" << tBase+".jpg" << tBase+".jpeg";
      tPaths.removeDuplicates();
      aProject.plateImages.insert(tNumber,tPaths);
      QString tLabel = QString("Plate %1").arg(tNumber);
      if (!tName.isEmpty())
        tLabel += " — " + tName.simplified().left(80);
      tLabel += QString("  (%1)").arg(tMembers.size());
      aProject.plates.insert(tNumber,tLabel);
    }
    aProject.multiplePlates = tOrder > 1;
    check(!aProject.multiplePlates || !aProject.plates.isEmpty(),
          "Multiple plates have no usable object and instance assignments.");
  }

  /** Studio arranges plates across a virtual workspace. Translate an off-bed
   * group together, preserving relative positions, Z and all linear transforms. */
  void localize(const QVector3D &aMin, const QVector3D &aMax)
  {
    QVector3D tOffset;
    for (int i = 0; i < 2; ++i)
    {
      if (mHasBed && (aMin[i] < mBedMin[i]-.01f || aMax[i] > mBedMax[i]+.01f))
        tOffset[i] = (mBedMin[i]+mBedMax[i]-aMin[i]-aMax[i])*.5f;
      else if (!mHasBed)
        tOffset[i] = 5.f-aMin[i];
    }
    if (tOffset.isNull())
      return;
    for (Reference &tItem : mItems)
    {
      QStringList tValues;
      for (int i = 0; i < 12; ++i)
      {
        float tValue = tItem.matrix(i%3,i/3);
        if (i >= 9)
          tValue += tOffset[i-9];
        tValues.append(QString::number(tValue,'g',9));
      }
      tItem.transform = tValues.join(' ');
    }
  }

  void readSettings(Project &aProject)
  {
    if (mEntries.contains(Settings))
    {
      const QJsonDocument tJson = QJsonDocument::fromJson(entry(Settings));
      check(tJson.isObject(), "Invalid project_settings.config JSON.");
      const QJsonObject tSettings = tJson.object();
      const QJsonArray tArea = tSettings.value("printable_area").toArray();
      bool tFirst = true;
      for (const QJsonValue &tPoint : tArea)
      {
        const QStringList tXY = tPoint.toString().split('x');
        if (tXY.size() != 2)
          continue;
        for (int i = 0; i < 2; ++i)
        {
          float tValue = coordinate(tXY.at(i));
          mBedMin[i] = tFirst ? tValue : qMin(mBedMin[i],tValue);
          mBedMax[i] = tFirst ? tValue : qMax(mBedMax[i],tValue);
        }
        tFirst = false;
      }
      mHasBed = mBedMax.x() > mBedMin.x() && mBedMax.y() > mBedMin.y();
      for (const QString &tKey : {QString("extruder_colour"),QString("filament_colour")})
      {
        const QJsonArray tList = tSettings.value(tKey).toArray();
        for (int i = 0; i < tList.size(); ++i)
        {
          QString tHex = tList.at(i).toString().trimmed();
          if (tHex.size() == 9 && tHex.startsWith('#'))
            tHex.truncate(7); // Studio uses #RRGGBBAA.
          QColor tColor(tHex);
          if (tColor.isValid())
          {
            Palette &tPalette = tKey == "filament_colour" ? aProject.filamentColors : aProject.extruderColors;
            tPalette[i+1] = tColor;
            aProject.colors[i+1] = tColor;
          }
        }
      }
    }
    if (!mEntries.contains(Parts))
      return;
    const QByteArray tXml = entry(Parts);
    QDomDocument tDoc;
    check(!tXml.contains("<!DOCTYPE") && !tXml.contains('\0') && tDoc.setContent(tXml) &&
          tDoc.documentElement().tagName() == "config", "Invalid model_settings.config XML.");
    readPlates(tDoc.documentElement(),aProject);
    for (QDomElement tNode = tDoc.documentElement().firstChildElement(); !tNode.isNull();
         tNode = tNode.nextSiblingElement())
    {
      if (tNode.tagName() != "object")
        continue;
      int tId = number(tNode.attribute("id"),1);
      check(!mSettings.contains(tId), "Duplicate object settings.");
      SettingsForObject &tSettings = mSettings[tId];
      tSettings.info = Info(tNode);
      for (QDomElement tPart = tNode.firstChildElement("part"); !tPart.isNull();
           tPart = tPart.nextSiblingElement("part"))
      {
        const QString tKind = tPart.attribute("subtype", "normal_part");
        if (tKind != "normal_part" && tKind != "0" && tKind != "model_part")
          mUnsupported.insert(tId);
        const int tPartId = number(tPart.attribute("id"));
        check(!tSettings.parts.contains(tPartId), "Duplicate part settings.");
        tSettings.parts.insert(tPartId,Info(tPart));
      }
    }
  }

  /** Stream triangle data. Production files may reuse IDs in different members. */
  void parse(const QString &aFile)
  {
    const QByteArray tXml = entry(aFile);
    if (aFile == mRoot && !mProject->isStudio())
    {
      // Paint-only Prusa archives have no settings files. Preserve the native
      // rewrite path so unrelated archive members survive the round trip.
      if (mProject->format == Project::Standard && tXml.contains("slic3rpe:mmu_segmentation") &&
          !tXml.contains("basematerials") && !tXml.contains("colorgroup"))
      {
        mNativePaint = true;
        return;
      }
      if (tXml.contains("cura:extruder_nr") || tXml.contains("Ultimaker Cura") ||
          tXml.contains("UltiMaker Cura"))
        mProject->format = Project::Cura;
      if (mProject->format == Project::Cura)
      {
        mProject->formatName = "UltiMaker Cura";
        curaSettings();
      }
    }
    const bool tStandard = mProject->format == Project::Standard;
    Groups tGroups;
    QXmlStreamReader tReader(tXml);
    PaintCodec::Format tFormat = PaintCodec::Legacy;
    Object *tObject = nullptr;
    int tEvents = 0;
    while (!tReader.atEnd())
    {
      tReader.readNext();
      if ((++tEvents % 8192) == 0)
        progress(12,QStringLiteral("Reading 3MF objects and paint"));
      check(!tReader.isDTD(),"Model DTDs are unsupported.");
      if (tReader.isEndElement() && tReader.name() == QLatin1String("object"))
        tObject = nullptr;
      if (!tReader.isStartElement())
        continue;
      const QXmlStreamAttributes tAttr = tReader.attributes();
      if (tReader.name() == QLatin1String("model"))
        check(tAttr.value("unit").isEmpty() || tAttr.value("unit") == QLatin1String("millimeter"),
              "Export this project in millimeters.");
      else if (tReader.name() == QLatin1String("metadata") &&
               tAttr.value("name") == QLatin1String("slic3rpe:MmPaintingVersion"))
        tFormat = PaintCodec::version(tReader.readElementText());
      else if (mProject->isStudio() && aFile == mRoot && tReader.name() == QLatin1String("metadata"))
      {
        if (tAttr.value("name") == QLatin1String("OrcaSlicer"))
          mProject->formatName = "OrcaSlicer";
        else if (tAttr.value("name") == QLatin1String("Application"))
        {
          const QString tApp = tReader.readElementText();
          if (tApp.contains("OrcaSlicer",Qt::CaseInsensitive))
            mProject->formatName = "OrcaSlicer";
          else if (tApp.contains("BambuStudio",Qt::CaseInsensitive) && mProject->formatName != "OrcaSlicer")
            mProject->formatName = "Bambu Studio";
        }
      }
      else if (tStandard && (tReader.name() == QLatin1String("basematerials") ||
                             tReader.name() == QLatin1String("colorgroup")))
        readGroup(tReader,tGroups);
      else if (mProject->format == Project::Cura && tObject &&
               (tReader.name() == QLatin1String("metadata") || tReader.name() == QLatin1String("setting")))
      {
        QString tKey = tAttr.value("name").toString();
        if (tKey.isEmpty())
          tKey = tAttr.value("key").toString();
        if (tKey == "cura:extruder_nr" || tKey == "extruder_nr")
        {
          const QString tValue = tAttr.hasAttribute("value") ? tAttr.value("value").toString()
                                                            : tReader.readElementText().trimmed();
          const int tPosition = number(tValue,-1);
          check(tPosition < 255,"Cura extruder position exceeds 254.");
          tObject->tool = tPosition+1;
        }
      }
      else if (tReader.name() == QLatin1String("object"))
      {
        const int tId = number(tAttr.value("id").toString(),1);
        check(!mFiles[aFile].contains(tId), "Duplicate object in model member.");
        tObject = &mFiles[aFile][tId];
        tObject->name = tAttr.value("name").toString();
        if (tStandard && tAttr.hasAttribute("pid"))
        {
          tObject->pid = number(tAttr.value("pid").toString(),1);
          if (tAttr.hasAttribute("pindex"))
            tObject->index = number(tAttr.value("pindex").toString());
          tObject->tool = material(tGroups,tObject->pid,tObject->index);
        }
      }
      else if (tReader.name() == QLatin1String("item") && aFile == mRoot)
      {
        int tId = number(tAttr.value("objectid").toString(),1);
        // Count occurrences before filtering. Two plates can share one object.
        const InstanceKey tKey(tId,mOccurrences[tId]++);
        if (mFilter && !mWanted.remove(tKey))
          continue;
        check(!mUnsupported.contains(tId),
              "The selected plate contains modifier, negative or support volumes.");
        check(tAttr.value("printable") != QLatin1String("0") &&
              tAttr.value("printable") != QLatin1String("false"),
              "Remove non-printable objects before converting.");
        mItems.append(Reference(aFile,tAttr));
      }
      else if (tObject && tReader.name() == QLatin1String("component"))
        tObject->children.append(Reference(aFile,tAttr));
      else if (tObject && tReader.name() == QLatin1String("vertex"))
      {
        check(++mVertices <= 3*Limit,"Too many vertices.");
        tObject->points.append(QVector3D(coordinate(tAttr.value("x").toString()),
                                         coordinate(tAttr.value("y").toString()),
                                         coordinate(tAttr.value("z").toString())));
      }
      else if (tObject && tReader.name() == QLatin1String("triangle"))
      {
        check(++mTriangles <= Limit,"More than three million triangles.");
        Triangle tTriangle;
        tTriangle.v[0] = number(tAttr.value("v1").toString());
        tTriangle.v[1] = number(tAttr.value("v2").toString());
        tTriangle.v[2] = number(tAttr.value("v3").toString());
        for (int tIndex : tTriangle.v)
          check(tIndex < tObject->points.size(),"Invalid triangle vertex.");
        tTriangle.paint = tAttr.value("paint_color").toString();
        if (tTriangle.paint.isEmpty())
          tTriangle.paint = convertPaint(tAttr.value("slic3rpe:mmu_segmentation").toString(),tFormat);
        else
          tTriangle.paint = convertPaint(tTriangle.paint,PaintCodec::Studio);
        if (tStandard && tTriangle.paint.isEmpty() &&
            (tAttr.hasAttribute("pid") || tAttr.hasAttribute("pindex") || tAttr.hasAttribute("p1")))
          tTriangle.paint = facePaint(tGroups,tAttr,*tObject);
        if (tTriangle.paint.isEmpty())
          tObject->unpainted = true;
        tObject->triangles.append(tTriangle);
      }
    }
    check(!tReader.hasError(),"Malformed 3MF model XML.");
  }

  const Object &object(const Reference &aRef)
  {
    if (!mFiles.contains(aRef.file))
    {
      check(mEntries.contains(aRef.file),"Missing component file in selected plate.");
      parse(aRef.file);
    }
    QMap<QString,QMap<int,Object>>::const_iterator tFile = mFiles.constFind(aRef.file);
    check(tFile != mFiles.constEnd() && tFile->contains(aRef.id),
          "Missing component file or object in 3MF project.");
    return tFile->constFind(aRef.id).value();
  }

  void collect(const Reference &aRef, const QMatrix4x4 &aMatrix, int aTool,
               const SettingsForObject &aSettings, QSet<int> &aMatched,
               QVector<Volume> &aVolumes, int aDepth)
  {
    check(aDepth < 64 && ++mVisits < 100000,"Invalid or excessive component tree.");
    const Object &tMesh = object(aRef);
    Info tInfo;
    if (aDepth || tMesh.children.isEmpty())
    {
      int tId = aRef.id;
      if (!aDepth && aSettings.parts.size() == 1)
        tId = aSettings.parts.firstKey();
      if (aSettings.parts.contains(tId))
      {
        tInfo = aSettings.parts.value(tId);
        aMatched.insert(tId);
      }
    }
    int tTool = tInfo.tool ? tInfo.tool : (tMesh.tool ? tMesh.tool : aTool);
    if (tMesh.tool)
      mProject->objectTools.insert(tMesh.tool);
    if (!tMesh.children.isEmpty())
    {
      check(tMesh.triangles.isEmpty(), "Mixed components and mesh in one object.");
      for (const Reference &tChild : tMesh.children)
        collect(tChild,aMatrix*tChild.matrix,tTool,aSettings,aMatched,aVolumes,aDepth+1);
      return;
    }
    check(!tMesh.triangles.isEmpty(), "Missing printable mesh.");
    if (!tTool && !tMesh.unpainted)
      tTool = tMesh.firstPaint;
    if (!tTool)
    {
      // Do not borrow a material from another object for uncolored faces.
      if (!mUnknown)
        mUnknown = ++mNextTool;
      tTool = mUnknown;
    }
    mWritten += tMesh.triangles.size();
    mPoints += tMesh.points.size();
    check(mWritten <= Limit && mPoints <= 3*Limit, "Expanded 3MF project is too large.");
    for (const Triangle &tTriangle : tMesh.triangles)
      mPaint += tTriangle.paint.size();
    check(mPaint <= 128*1024*1024,"Expanded triangle paint exceeds 128 MiB.");
    aVolumes.append(Volume{&tMesh,aMatrix,tInfo.name.isEmpty() ? tMesh.name : tInfo.name,tTool});
  }

  /** Bake component transforms once. Keep the build transform on each instance.
   * Triangle order and subdivision strings must stay aligned with part edits. */
  void assemble(Project &aProject)
  {
    QXmlStreamWriter tModel(&aProject.convertedModel), tParts(&aProject.convertedParts);
    tModel.writeStartDocument();
    tModel.writeStartElement("model");
    tModel.writeDefaultNamespace("http://schemas.microsoft.com/3dmanufacturing/core/2015/02");
    tModel.writeNamespace("http://schemas.slic3r.org/3mf/2017/06","slic3rpe");
    tModel.writeAttribute("unit","millimeter");
    for (const QString &tKey : {QString("slic3rpe:Version3mf"),QString("slic3rpe:MmPaintingVersion")})
    {
      tModel.writeStartElement("metadata");
      tModel.writeAttribute("name",tKey);
      tModel.writeCharacters(mExtendedPaint && tKey.endsWith("MmPaintingVersion") ? "2" : "1");
      tModel.writeEndElement();
    }
    tModel.writeStartElement("resources");
    tParts.writeStartElement("config");
    int tId = 0;
    QVector3D tMin, tMax;
    bool tFirstPoint = true;
    for (const Reference &tItem : mItems)
    {
      const SettingsForObject tOptions = mSettings.value(tItem.id);
      QVector<Volume> tVolumes;
      QSet<int> tMatched;
      if (tOptions.info.tool)
        aProject.objectTools.insert(tOptions.info.tool);
      const int tDefault = aProject.format == Project::Standard ? 0 : 1;
      collect(tItem,QMatrix4x4(),tOptions.info.tool ? tOptions.info.tool : tDefault,
              tOptions,tMatched,tVolumes,0);
      check(tMatched.size() == tOptions.parts.size(), "Cannot resolve the object's part assignments.");
      const QString tNumber = QString::number(++tId);
      tParts.writeStartElement("object");
      tParts.writeAttribute("id",tNumber);
      tParts.writeAttribute("instances_count","1");
      QString tName = tOptions.info.name.isEmpty() ? object(tItem).name : tOptions.info.name;
      metadata(tParts,"object","name",tName.isEmpty() ? "Object "+tNumber : tName);
      tModel.writeStartElement("object");
      tModel.writeAttribute("id",tNumber);
      tModel.writeAttribute("type","model");
      tModel.writeStartElement("mesh");
      tModel.writeStartElement("vertices");
      int tOffset = 0, tFirst = 0;
      for (const Volume &tVolume : tVolumes)
        for (const QVector3D &tPoint : tVolume.mesh->points)
        {
          if ((++tOffset % 8192) == 0)
            progress(24,QStringLiteral("Positioning components"));
          const QVector3D tPos = tVolume.matrix.map(tPoint);
          if (aProject.multiplePlates)
          {
            const QVector3D tWorld = tItem.matrix.map(tPos);
            for (int i = 0; i < 2; ++i)
            {
              tMin[i] = tFirstPoint ? tWorld[i] : qMin(tMin[i],tWorld[i]);
              tMax[i] = tFirstPoint ? tWorld[i] : qMax(tMax[i],tWorld[i]);
            }
            tFirstPoint = false;
          }
          tModel.writeEmptyElement("vertex");
          tModel.writeAttribute("x",QString::number(tPos.x(),'g',9));
          tModel.writeAttribute("y",QString::number(tPos.y(),'g',9));
          tModel.writeAttribute("z",QString::number(tPos.z(),'g',9));
        }
      tModel.writeEndElement();
      tModel.writeStartElement("triangles");
      tOffset = 0;
      for (const Volume &tVolume : tVolumes)
      {
        tParts.writeStartElement("volume");
        tParts.writeAttribute("firstid",QString::number(tFirst));
        tParts.writeAttribute("lastid",QString::number(tFirst+tVolume.mesh->triangles.size()-1));
        metadata(tParts,"volume","name",tVolume.name.isEmpty()
                 ? QString("Part %1").arg(tFirst+1) : tVolume.name);
        metadata(tParts,"volume","volume_type","ModelPart");
        metadata(tParts,"volume","extruder",QString::number(tVolume.tool));
        tParts.writeEndElement();
        for (const Triangle &tTriangle : tVolume.mesh->triangles)
        {
          if ((++tFirst % 8192) == 0)
            progress(32,QStringLiteral("Converting triangle paint"));
          tModel.writeEmptyElement("triangle");
          tModel.writeAttribute("v1",QString::number(tOffset+tTriangle.v[0]));
          tModel.writeAttribute("v2",QString::number(tOffset+tTriangle.v[1]));
          tModel.writeAttribute("v3",QString::number(tOffset+tTriangle.v[2]));
          if (!tTriangle.paint.isEmpty())
            tModel.writeAttribute("slic3rpe:mmu_segmentation",tTriangle.paint);
        }
        tOffset += tVolume.mesh->points.size();
      }
      tModel.writeEndElement(); // triangles
      tModel.writeEndElement(); // mesh
      tModel.writeEndElement(); // object
      tParts.writeEndElement();
    }
    tParts.writeEndDocument();
    tModel.writeEndElement();
    if (aProject.multiplePlates)
      localize(tMin,tMax);
    tModel.writeStartElement("build");
    tId = 0;
    for (const Reference &tItem : mItems)
    {
      tModel.writeEmptyElement("item");
      tModel.writeAttribute("objectid",QString::number(++tId));
      if (!tItem.transform.isEmpty())
        tModel.writeAttribute("transform",tItem.transform);
    }
    tModel.writeEndDocument();
    // External component files are parsed lazily during collect(). They can
    // introduce a tool above 16 after the initial version tag was written.
    if (mExtendedPaint)
    {
      const QByteArray tTag = "name=\"slic3rpe:MmPaintingVersion\">";
      const int tOffset = aProject.convertedModel.indexOf(tTag);
      check(tOffset >= 0,"Missing paint version in converted model.");
      aProject.convertedModel[tOffset+tTag.size()] = '2';
    }
    check(!tModel.hasError() && !tParts.hasError(), "Cannot prepare PrusaSlicer geometry.");
  }

public:
  Converter(zip_t *aZip, LoadProgress *aProgress) : mZip(aZip), mProgress(aProgress) {}

  bool read(Project &aProject, int aPlate)
  {
    for (zip_int64_t i = 0; i < zip_get_num_entries(mZip,0); ++i)
    {
      zip_stat_t tStat;
      check(zip_stat_index(mZip,i,0,&tStat) == 0,"Cannot inspect archive.");
      const QString tName = QString::fromUtf8(tStat.name).toLower();
      check(!mEntries.contains(tName),"Duplicate file in 3MF.");
      mEntries.insert(tName,i);
    }
    const bool tStudio = mEntries.contains(Settings) || mEntries.contains(Parts);
    if (!tStudio && (mEntries.contains("metadata/slic3r_pe_model.config") ||
                     mEntries.contains("metadata/slic3r_pe.config") ||
                     mEntries.contains("metadata/prusa_slicer_full_spectrum.json")))
      return false;
    if (!tStudio && !mEntries.contains(mRoot) && mEntries.contains("_rels/.rels"))
    {
      QXmlStreamReader tRels(entry("_rels/.rels"));
      while (!tRels.atEnd())
      {
        tRels.readNext();
        check(!tRels.isDTD(),"Unsupported relationship DTD.");
        if (tRels.isStartElement() && tRels.name()==QLatin1String("Relationship") &&
            tRels.attributes().value("Type").toString().endsWith("/3dmodel"))
        {
          QString tPath = tRels.attributes().value("Target").toString().toLower();
          if (tPath.startsWith('/'))
            tPath.remove(0,1);
          check(tPath.endsWith(".model") && !tPath.contains(':') && !tPath.contains(".."),
                "Invalid model relationship.");
          mRoot = tPath;
        }
      }
    }
    if (!tStudio && !mEntries.contains(mRoot))
      return false;
    check(mEntries.contains(mRoot) && !mEntries.contains("metadata/slic3r_pe_model.config"),
          "Missing or ambiguous project model.");
    mProject = &aProject;
    aProject.format = tStudio ? Project::Studio : Project::Standard;
    aProject.formatName = tStudio ? "Bambu Studio / OrcaSlicer" : "Standard 3MF";
    if (!tStudio)
      for (const QString &tPath : mEntries.keys())
        if (tPath.startsWith("cura/"))
          aProject.format = Project::Cura;
    for (QMap<QString,zip_uint64_t>::const_iterator i = mEntries.constBegin();
         i != mEntries.constEnd(); ++i)
    {
      check(!i.key().endsWith(".gcode") && !i.key().startsWith("_xmlsignatures/"),
            "Use an unsigned, unsliced project.");
    }
    if (tStudio)
      readSettings(aProject);
    if (aPlate < 0 && aProject.needsPlate())
      return true;
    if (!aProject.plates.isEmpty())
    {
      aProject.plate = aPlate > 0 ? aPlate : aProject.plates.firstKey();
      check(aProject.plates.contains(aProject.plate),"This plate is missing or empty.");
      mWanted = mPlates.value(aProject.plate);
      mFilter = true;
    }
    parse(mRoot);
    if (mNativePaint)
    {
      aProject.format = Project::Prusa;
      aProject.formatName = "PrusaSlicer";
      return false;
    }
    check(mWanted.isEmpty(),"Selected plate refers to a missing build instance.");
    check(!mItems.isEmpty(),"Missing 3MF build items.");
    assemble(aProject);
    return true;
  }
};
} // namespace

bool StudioImport::read(zip_t *aZip, Project &aProject, LoadProgress *aProgress, int aPlate)
{
  return Converter(aZip,aProgress).read(aProject,aPlate);
}

/** Build a fresh package. No vendor settings, scripts or obsolete relationships
 * are carried over. Nozzle count is needed for PrusaSlicer's color slots. */
void StudioImport::write(const QString &aPath, const QByteArray &aModel, const QByteArray &aParts,
                         const Palette &aRack, LoadProgress *aProgress, const QJsonArray &aMixes,
                         const QString &aTarget)
{
  QStringList tColors, tNozzles;
  for (int i = 1; i <= aRack.size(); ++i)
  {
    tColors << aRack.value(i).name().toUpper();
    tNozzles << "0.4";
  }
  QMap<QString,QByteArray> tFiles;
  tFiles["[Content_Types].xml"] =
      "<Types xmlns=\"http://schemas.openxmlformats.org/package/2006/content-types\">"
      "<Default Extension=\"rels\" ContentType=\"application/vnd.openxmlformats-package.relationships+xml\"/>"
      "<Default Extension=\"model\" ContentType=\"application/vnd.ms-package.3dmanufacturing-3dmodel+xml\"/>"
      "<Default Extension=\"config\" ContentType=\"text/plain\"/></Types>";
  if (!aMixes.isEmpty())
  {
    tFiles["Metadata/Prusa_Slicer_full_spectrum.json"] =
        QJsonDocument(ColorMix::encode(aRack,aMixes)).toJson(QJsonDocument::Compact);
    tFiles["[Content_Types].xml"].replace("</Types>",
        "<Default Extension=\"json\" ContentType=\"application/json\"/></Types>");
  }
  tFiles["_rels/.rels"] =
      "<Relationships xmlns=\"http://schemas.openxmlformats.org/package/2006/relationships\">"
      "<Relationship Id=\"rel0\" Target=\"/3D/3dmodel.model\" "
      "Type=\"http://schemas.microsoft.com/3dmanufacturing/2013/01/3dmodel\"/></Relationships>";
  tFiles["3D/3dmodel.model"] = aModel;
  tFiles["Metadata/Slic3r_PE_model.config"] = aParts;
  tFiles["Metadata/Slic3r_PE.config"] =
      QString("; printer_technology = FFF\n; nozzle_diameter = %1\n; extruder_colour = %2\n"
              "; filament_colour = %2\n").arg(tNozzles.join(','),tColors.join(';')).toUtf8();
  QByteArray &tSettings = tFiles["Metadata/Slic3r_PE.config"];
  tSettings = PrinterTarget::apply(tSettings,aTarget,aRack);
  std::unique_ptr<zip_t,decltype(&zip_discard)> tZip(
      zip_open(aPath.toUtf8().constData(), ZIP_CREATE | ZIP_TRUNCATE, nullptr),zip_discard);
  check(bool(tZip),"Cannot create temporary PrusaSlicer project.");
  for (QMap<QString,QByteArray>::const_iterator i = tFiles.constBegin(); i != tFiles.constEnd(); ++i)
  {
    zip_source_t *tSource = zip_source_buffer(tZip.get(),i.value().constData(),i.value().size(),0);
    check(tSource != nullptr,"Cannot allocate archive buffer.");
    if (zip_file_add(tZip.get(),i.key().toUtf8().constData(),tSource,ZIP_FL_ENC_UTF_8) < 0)
    {
      zip_source_free(tSource);
      throw std::runtime_error("Cannot write PrusaSlicer project member.");
    }
  }
  if (aProgress)
    aProgress->report(85,QStringLiteral("Compressing PrusaSlicer project"));
  check(zip_close(tZip.get()) == 0,"Could not finalize converted project.");
  tZip.release();
}
