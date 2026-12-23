#include "ColorMix.h"
#include "third_party/prusa_fdm_mixer/prusa_fdm_mixer.hpp"
#include <algorithm>
#include <limits>

namespace ColorMix
{
namespace Mixer = prusa_fdm_mixer;

QColor preview(const QJsonObject &aMix, const Palette &aRack)
{
  const QJsonArray tParts = aMix.value("components").toArray();
  std::vector<Mixer::Part> tInput;
  double tTotal = 0;
  for (int i = 0; i < tParts.size(); ++i)
  {
    const QJsonObject tPart = tParts.at(i).toObject();
    const QColor tColor = aRack.value(tPart.value("extruder").toInt());
    if (!tColor.isValid())
      return QColor();
    double tWeight = tPart.value("ratio").toDouble();
    if (gradient(aMix))
    {
      const double tAt = tPart.value("position").toDouble();
      const double tLeft = i ? (tAt + tParts.at(i-1).toObject().value("position").toDouble())/2 : 0;
      const double tRight = i+1 < tParts.size()
          ? (tAt + tParts.at(i+1).toObject().value("position").toDouble())/2 : 1;
      tWeight = tRight - tLeft;
    }
    tInput.push_back({tColor.name().toStdString(),tWeight});
    tTotal += tWeight;
  }
  if (tTotal <= 0)
    return QColor();
  for (Mixer::Part &tPart : tInput)
    tPart.ratio /= tTotal;
  const Mixer::RGB tRgb = Mixer::mix_rgb(tInput);
  return QColor(tRgb.r,tRgb.g,tRgb.b);
}

namespace
{
/** One candidate serves all target colors. Prefer a simpler recipe on a tie. */
struct Candidate
{
  Mixer::LAB lab;
  int first, second, third, a, b;
  QJsonArray components() const
  {
    QJsonArray tParts;
    tParts.append(QJsonObject{{"extruder",first},{"ratio",a/20.0}});
    tParts.append(QJsonObject{{"extruder",second},{"ratio",b/20.0}});
    if (third)
      tParts.append(QJsonObject{{"extruder",third},{"ratio",(20-a-b)/20.0}});
    return tParts;
  }
};

QVector<Candidate> candidates(const Palette &aRack)
{
  QSet<QRgb> tSeen;
  QVector<int> tIds;
  QVector<std::string> tHex(aRack.size()+1);
  for (int i = 1; i <= aRack.size(); ++i)
  {
    const QColor tColor = aRack.value(i);
    if (!tColor.isValid() || tSeen.contains(tColor.rgb()))
      continue;
    tIds.append(i);
    tSeen.insert(tColor.rgb());
    tHex[i] = tColor.name().toStdString();
  }
  QVector<Candidate> tOptions;
  for (int i : tIds)
    for (int j : tIds)
      if (j > i)
        for (int a = 1; a < 20; ++a)
        {
          const Mixer::RGB tRgb = Mixer::mix_rgb({{tHex[i],a/20.0},{tHex[j],(20-a)/20.0}});
          tOptions.append(Candidate{Mixer::rgb_to_lab(tRgb),i,j,0,a,20-a});
        }
  // Bound work on large feeder banks. Eight-spool racks use 5% increments.
  const int tStep = tIds.size() <= 10 ? 1 : tIds.size() <= 18 ? 2 : 4;
  for (int i : tIds)
    for (int j : tIds)
      if (j > i)
        for (int k : tIds)
          if (k > j)
            for (int a = tStep; a < 20; a += tStep)
              for (int b = tStep; a+b < 20; b += tStep)
              {
                const Mixer::RGB tRgb = Mixer::mix_rgb({{tHex[i],a/20.0},{tHex[j],b/20.0},
                                                        {tHex[k],(20-a-b)/20.0}});
                tOptions.append(Candidate{Mixer::rgb_to_lab(tRgb),i,j,k,a,b});
              }
  return tOptions;
}

Mixer::LAB lab(const QColor &aColor)
{
  return Mixer::rgb_to_lab(Mixer::hex_to_rgb(aColor.name().toStdString()));
}

/** Calculate candidate colors just once per Auto-match. */
class BlendSearch
{
  QVector<Candidate> tOptions;
  bool tSearched = false;
public:
  double improve(QJsonObject &tMix, const Mixer::LAB &tLab, const Palette &aRack)
  {

    const QColor tPrior = preview(tMix,aRack);
    double tBest = tPrior.isValid() ? Mixer::delta_e_2000(tLab,lab(tPrior))
                                    : std::numeric_limits<double>::max();
    if (tBest < 0.00001)
      return tBest;
    if (!tSearched)
    {
      tOptions = candidates(aRack);
      tSearched = true;
    }
    const Candidate *tWinner = nullptr;
    for (const Candidate &tOption : tOptions)
    {
      const double tError = Mixer::delta_e_2000(tLab,tOption.lab);
      if (tError + 1e-8 < tBest)
      {
        tBest = tError;
        tWinner = &tOption;
      }
    }
    if (tWinner)
    {
      tMix["components"] = tWinner->components();
      tMix["color"] = preview(tMix,aRack).name();
    }
    return tBest;
  }
};
}

QJsonArray fit(const Project &aProject, const Palette &aSource, const Palette &aRack,
               const QJsonArray &aCurrent)
{
  if (aProject.mixes.isEmpty() || aRack.size()<2 ||
      aCurrent.size()+aRack.size()>Project::MaxDestinations)
    return aCurrent;
  QJsonArray tResult = aCurrent;
  BlendSearch tSearch;
  for (int i = 0; i < tResult.size(); ++i)
  {
    QJsonObject tMix = tResult.at(i).toObject();
    const int tId = tMix.value("id").toInt();
    const int tSourceIndex = indexOf(aProject.mixes,tId);
    // Recipes created or edited manually have no imported ID.
    if (tSourceIndex < 0 || gradient(tMix))
      continue;
    const QColor tGoal = aSource.value(tId,aProject.colors.value(tId));
    if (!tGoal.isValid())
      continue;
    tSearch.improve(tMix,lab(tGoal),aRack);
    tResult[i] = tMix;
  }
  return tResult;
}

Plan match(const Project &aProject, const Palette &aSource, const Palette &aRack,
           const QJsonArray &aCurrent, const PartEdits &aEdits, Mode aMode)
{
  Plan tPlan;
  BlendSearch tSearch;
  const int tCount = aRack.size();
  const bool tPhysical = aMode == Mode::Physical;
  if (tCount < 1 || (aMode == Mode::All && tCount < 2))
    throw std::runtime_error("All virtual colors requires at least two loaded spools.");

  // Keep manual recipes and part-specific references across changes of mode.
  // Source IDs identify generated recipes even after their slot number changes.
  QMap<int,int> tSlots;
  if (!tPhysical)
  {
    QSet<int> tPinned;
    for (int tTool : aEdits)
      tPinned.insert(tTool);
    for (int i = 0; i < aCurrent.size(); ++i)
    {
      const QJsonObject tOld = aCurrent.at(i).toObject();
      const int tSlot = tCount+i+1;
      if (!tOld.contains("id") || tPinned.contains(tSlot))
      {
        tPlan.mixes.append(tOld);
        tSlots[tSlot] = tCount+tPlan.mixes.size();
      }
    }
  }
  for (PartEdits::const_iterator it = aEdits.begin(); it != aEdits.end(); ++it)
  {
    const int tOld = it.value();
    if (tOld <= tCount)
      tPlan.edits.insert(it.key(),tOld);
    else if (!tPhysical)
      tPlan.edits.insert(it.key(),tSlots.value(tOld));
  }

  // Visit imported blends before physical tools so V1..Vn stay in file order.
  QList<int> tOrder;
  for (const QJsonValue &tValue : aProject.mixes)
  {
    const int tId = tValue.toObject().value("id").toInt();
    if (aSource.contains(tId))
      tOrder.append(tId);
  }
  for (int tId : aSource.keys())
    if (!tOrder.contains(tId))
      tOrder.append(tId);

  for (int tId : tOrder)
  {
    const QColor tGoal = aSource.value(tId);
    if (!tGoal.isValid())
      throw std::runtime_error("Set each source color before matching.");
    const Mixer::LAB tLab = lab(tGoal);
    double tError = std::numeric_limits<double>::max();
    int tTarget = 0;
    for (int i = 1; i <= tCount; ++i)
    {
      const QColor tSpool = aRack.value(i);
      if (!tSpool.isValid())
        continue;
      const double tDistance = Mixer::delta_e_2000(tLab,lab(tSpool));
      if (tDistance < tError)
      {
        tError = tDistance;
        tTarget = i;
      }
    }
    if (!tTarget)
      throw std::runtime_error("Set your printer spool colors first.");
    tPlan.map[tId] = tTarget;
    if (tPhysical || (aMode == Mode::Needed && (tError <= 2.0 || tCount < 2)))
      continue;

    const int tOriginal = indexOf(aProject.mixes,tId);
    QJsonObject tMix = tOriginal >= 0 ? aProject.mixes.at(tOriginal).toObject() :
        QJsonObject{{"kind","fullspectrum"},{"id",tId}};
    if (!valid(QJsonArray{tMix},tCount))
      tMix = QJsonObject{{"kind","fullspectrum"},{"id",tId}};
    const double tBlendError = gradient(tMix)
        ? Mixer::delta_e_2000(tLab,lab(preview(tMix,aRack)))
        : tSearch.improve(tMix,tLab,aRack);
    int tBestSlot = 0;
    double tBest = aMode == Mode::All ? std::numeric_limits<double>::max() : tError;
    for (int i = 0; i < tPlan.mixes.size(); ++i)
    {
      const QJsonObject tExisting = tPlan.mixes.at(i).toObject();
      if (gradient(tExisting) && tExisting != tMix)
        continue;
      const double tDistance = Mixer::delta_e_2000(tLab,lab(preview(tExisting,aRack)));
      if (tDistance + 1e-8 < tBest)
      {
        tBest = tDistance;
        tBestSlot = tCount+i+1;
      }
    }
    if (tBlendError + 1e-8 < tBest)
    {
      if (tCount + tPlan.mixes.size() >= Project::MaxDestinations)
        throw std::runtime_error("Too many virtual tools. Try physical colors only.");
      tPlan.mixes.append(tMix);
      tBestSlot = tCount+tPlan.mixes.size();
    }
    if (tBestSlot)
      tPlan.map[tId] = tBestSlot;
    else if (aMode == Mode::All)
      throw std::runtime_error("Load at least two distinct spool colors to create blends.");
  }
  if (!valid(tPlan.mixes,tCount))
    throw std::runtime_error("Invalid ColorMix recipe. Check your loaded spools.");
  return tPlan;
}
}
