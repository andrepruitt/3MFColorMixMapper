// UNCLASSIFIED
// Copyright (c) 2026 Salt City Software
//------------------------------------------------------------------------------
/**
 * @file PaintCodec.cpp
 * @brief Decode and encode Prusa triangle paint records.
 * @date 2026-12-25
 *
 * @details Subdivisions and material assignments share a compact bit stream. Keep the read and write
 *    order consistent for split triangles.
 *
 * @param None. Inputs are documented on the individual functions.
 *
 * @return No file-level return value.
 */
//------------------------------------------------------------------------------

#include "PaintCodec.hpp"

namespace ColorMapper
{
namespace PaintCodec
{
//------------------------------------------------------------------------------
/**
 * @brief Interpret Prusa painting metadata before decoding any leaves.
 *
 * @details The version determines how the reader interprets larger material identifiers.
 *
 * @param aText Contents of the MmPaintingVersion metadata element.
 *
 * @return Paint encoding selected by the version metadata.
 * @throws std::runtime_error The version is not 0, 1 or 2.
 */
//------------------------------------------------------------------------------
Format version(const QString &aText)
{
   const QString tVersion = aText.trimmed();
   if (tVersion != "1" && tVersion != "2" && tVersion != "0")
   {
      throw std::runtime_error("Unsupported 3MF triangle painting version.");
   }
   return tVersion == "2" ? Extended : Legacy;
}

//------------------------------------------------------------------------------
/**
 * @brief Consume one hexadecimal digit from the right end of the unread prefix.
 *
 * @details A malformed character cannot be interpreted as an inherited tool.
 *
 * @param aText Entire encoded triangle tree.
 * @param aCursor Current digit position, updated during decoding.
 *
 * @return Next hexadecimal digit read from the encoded tree.
 * @throws std::runtime_error The next digit is missing or is not hexadecimal.
 */
//------------------------------------------------------------------------------
int digit(const QString &aText, int &aCursor)
{
   static const QString tDigits = QStringLiteral("0123456789ABCDEF");
   const int tValue = aCursor > 0 ? tDigits.indexOf(aText.at(--aCursor).toUpper()) : -1;
   if (tValue < 0)
   {
      throw std::runtime_error("Missing or invalid triangle paint digit.");
   }
   return tValue;
}

//------------------------------------------------------------------------------
/**
 * @brief Decode a terminal paint node after its first digit.
 *
 * @details Legacy EC and FC represent tools 17 and 18. Version 2 uses EC to introduce an extension
 *    byte. The caller advances through a shared record as each terminal value is consumed.
 *
 * @param aCode Encoded tool value.
 * @param aText Entire encoded triangle tree.
 * @param aCursor Current digit position, updated during decoding.
 * @param aFormat Paint encoding version.
 *
 * @return Tool number from 1 through 255, or zero for inherited paint.
 * @throws std::runtime_error The extension is truncated, malformed or exceeds tool 255.
 */
//------------------------------------------------------------------------------
int leaf(int aCode, const QString &aText, int &aCursor, Format aFormat)
{
   // The low two bits describe subdivision. The caller has established that
   // this node is a leaf, so its remaining bits select the tool or an escape.
   int tTool = aCode >> 2;
   if (tTool == 3)
   {
      int tExtra = digit(aText, aCursor);
      if (aFormat == Extended && tExtra == 14)
      {
         const int tLow = digit(aText, aCursor);
         tTool = 17 + tLow + 16 * digit(aText, aCursor);
      }
      else
      {
         // Bambu and Orca use F as a continuation in paint_color.
         while (aFormat == Studio && tExtra == 15)
         {
            tTool += 15;
            if (tTool > 255)
            {
               throw std::runtime_error("Invalid Studio paint extension.");
            }
            tExtra = digit(aText, aCursor);
         }
         tTool += tExtra;
      }
      if (tTool > 255)
      {
         throw std::runtime_error("Triangle tool number exceeds 255.");
      }
   }
   return tTool;
}

//------------------------------------------------------------------------------
/**
 * @brief Append one leaf in traversal order.
 *
 * @details Reverse the complete tree once before writing XML. Extend the encoding only when required
 *    by the destination ID.
 *
 * @param aResult Destination paint string.
 * @param aTool Zero for inherited paint or a destination ID from 1 through 255.
 * @param aExtended Accumulated flag. Set to true for tools above 16 and never cleared here.
 *
 * @return None.
 * @throws std::runtime_error The destination is outside the supported range.
 */
//------------------------------------------------------------------------------
void append(QString &aResult, int aTool, bool &aExtended)
{
   static const QString tDigits = QStringLiteral("0123456789ABCDEF");
   if (aTool < 0 || aTool > 255)
   {
      throw std::runtime_error("Invalid triangle paint tool.");
   }
   if (aTool < 3)
   {
      aResult += tDigits.at(4 * aTool);
   }
   else if (aTool <= 16)
   {
      aResult += 'C';
      aResult += tDigits.at(aTool - 3);
   }
   else
   {
      aExtended = true;
      const int tValue = aTool - 17;
      // The reader walks backward. Write the low nibble first here because
      // the caller reverses the complete traversal before storing it.
      aResult += QStringLiteral("CE");
      aResult += tDigits.at(tValue & 15);
      aResult += tDigits.at(tValue >> 4);
   }
}
} // namespace PaintCodec
} // namespace ColorMapper

// UNCLASSIFIED
