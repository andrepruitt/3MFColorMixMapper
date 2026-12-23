#pragma once
#include <QString>
#include <stdexcept>

/** Triangle strings store the root at the right. Only leaf states use the
 * extended format. Split orientation and child ordering are independent. */
namespace PaintCodec
{
enum Format { Legacy, Extended, Studio };

inline Format version(const QString &aText)
{
  const QString tVersion = aText.trimmed();
  if (tVersion != "1" && tVersion != "2" && tVersion != "0")
    throw std::runtime_error("Unsupported 3MF triangle painting version.");
  return tVersion == "2" ? Extended : Legacy;
}

inline int digit(const QString &aText, int &aCursor)
{
  static const QString tDigits = QStringLiteral("0123456789ABCDEF");
  const int tValue = aCursor > 0 ? tDigits.indexOf(aText.at(--aCursor).toUpper()) : -1;
  if (tValue < 0)
    throw std::runtime_error("Missing or invalid triangle paint digit.");
  return tValue;
}

/** Decode a leaf after its first digit. Old Mapper projects used EC and FC
 * for 17 and 18. Prusa painting version 2 reserves EC for a following byte. */
inline int leaf(int aCode, const QString &aText, int &aCursor, Format aFormat)
{
  int tTool = aCode >> 2;
  if (tTool == 3)
  {
    int tExtra = digit(aText,aCursor);
    if (aFormat == Extended && tExtra == 14)
    {
      const int tLow = digit(aText,aCursor);
      tTool = 17 + tLow + 16 * digit(aText,aCursor);
    }
    else
    {
      // Bambu and Orca use F as a continuation in paint_color.
      while (aFormat == Studio && tExtra == 15)
      {
        tTool += 15;
        if (tTool > 255)
          throw std::runtime_error("Invalid Studio paint extension.");
        tExtra = digit(aText,aCursor);
      }
      tTool += tExtra;
    }
    if (tTool > 255)
      throw std::runtime_error("Triangle tool number exceeds 255.");
  }
  return tTool;
}

/** Append in traversal order. The caller reverses the complete tree once. */
inline void append(QString &aResult, int aTool, bool &aExtended)
{
  static const QString tDigits = QStringLiteral("0123456789ABCDEF");
  if (aTool < 0 || aTool > 255)
    throw std::runtime_error("Invalid triangle paint tool.");
  if (aTool < 3)
    aResult += tDigits.at(4*aTool);
  else if (aTool <= 16)
  {
    aResult += 'C';
    aResult += tDigits.at(aTool-3);
  }
  else
  {
    aExtended = true;
    const int tValue = aTool-17;
    aResult += QStringLiteral("CE");
    aResult += tDigits.at(tValue & 15);
    aResult += tDigits.at(tValue >> 4);
  }
}
}
