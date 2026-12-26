// UNCLASSIFIED
// Copyright (c) 2026 Salt City Software
//------------------------------------------------------------------------------
/**
 * @file PrinterIcons.cpp
 * @brief Draw compact illustrations for printer families.
 * @date 2026-12-25
 *
 * @details The same preset can appear at several widget sizes. Keep the illustration independent of
 *    the active spool palette.
 *
 * @param None. Inputs are documented on the individual functions.
 *
 * @return No file-level return value.
 */
//------------------------------------------------------------------------------

#include "PrinterIcons.hpp"

namespace ColorMapper
{
//------------------------------------------------------------------------------
/**
 * @brief Draw the feeder or printer body beside the tool count.
 *
 * @details Draw the family-specific equipment before composing the slot-count label.
 *
 * @param aPainter Painter already scaled to icon coordinates.
 * @param aModel Printer shape and physical slot count.
 * @param aAccent Highlight color for the selected family.
 *
 * @return None.
 */
//------------------------------------------------------------------------------
static void drawPrinter(QPainter &aPainter, const PrinterPreset &aModel, const QColor &aAccent)
{
   const bool tFeed = aModel.mShape == PrinterPreset::Feeder || aModel.mShape == PrinterPreset::Cabinet;
   const int tTop = tFeed ? 13 : 4;
   aPainter.drawRoundedRect(3, tTop, 28, 29 - tTop, tFeed ? 4 : 1, tFeed ? 4 : 1);
   aPainter.drawLine(6, 25, 28, 25);
   aPainter.setPen(Qt::NoPen);
   aPainter.setBrush(aAccent);
   if (tFeed)
   {
      for (int tI = 0; tI < 4; ++tI)
      {
         aPainter.drawRoundedRect(6 + 6 * tI, 16, 4, 8, 1, 1);
      }
      const int tMarks = qMin(4, (aModel.mCount + 3) / 4);
      for (int tI = 0; tI < tMarks; ++tI)
      {
         aPainter.drawRoundedRect(5 + 6 * tI, 7, 5, 3, 1, 1);
      }
   }
   else if (aModel.mShape == PrinterPreset::OpenFrame)
   {
      aPainter.drawRect(4, 12, 26, 2);
      aPainter.drawRect(14, 11, 7, 7);
      for (int tI = 0; tI < aModel.mCount; ++tI)
      {
         aPainter.drawRect(6 + tI * 5, 2, 3, 5);
      }
   }
   else
   {
      for (int tI = 0; tI < aModel.mCount; ++tI)
      {
         aPainter.drawRect(QRectF(6 + tI * 23.0 / aModel.mCount, 7, 21.0 / aModel.mCount - 1, 6));
      }
      aPainter.drawRect(12, 19, 10, 5);
   }
}

//------------------------------------------------------------------------------
/**
 * @brief Draw equipment silhouettes and the input count at double resolution.
 *
 * @details Render at a larger working resolution so the edges survive downsampling in the picker.
 *
 * @param aModel Printer model.
 *
 * @return Icon for the specified printer.
 */
//------------------------------------------------------------------------------
QIcon printerIcon(const PrinterPreset &aModel)
{
   QPixmap tImage(126, 68);
   tImage.fill(Qt::transparent);
   QPainter tP(&tImage);
   tP.scale(2, 2);
   tP.setRenderHint(QPainter::Antialiasing);
   const QColor tAccent(aModel.mShape == PrinterPreset::Cabinet                                          ? "#62c4fe"
                        : aModel.mShape == PrinterPreset::Lite || aModel.mShape == PrinterPreset::Feeder ? "#55d594"
                                                                                                         : "#ff812a");
   tP.setPen(QPen(QColor("#eceff4"), 1.5, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
   // Use the preset family to select the silhouette before adding the slot count.
   if (aModel.mShape == PrinterPreset::Custom)
   {
      for (int tI = 0; tI < 3; ++tI)
      {
         tP.drawLine(5, 8 + tI * 9, 30, 8 + tI * 9);
         tP.setBrush(tAccent);
         tP.drawEllipse(QPoint(tI == 1 ? 23 : 11, 8 + tI * 9), 3, 3);
      }
   }
   else if (aModel.mShape == PrinterPreset::Lite)
   {
      tP.drawLine(17, 7, 17, 30);
      tP.drawLine(6, 31, 28, 31);
      tP.setBrush(tAccent);
      for (int tX : {10, 24})
      {
         for (int tY : {8, 21})
         {
            tP.drawEllipse(QPoint(tX, tY), 5, 5);
         }
      }
   }
   else
   {
      drawPrinter(tP, aModel, tAccent);
   }
   tP.setPen(Qt::NoPen);
   tP.setBrush(tAccent);
   tP.drawRoundedRect(38, 6, 24, 22, 6, 6);
   QFont tFont = tP.font();
   tFont.setPixelSize(13);
   tFont.setBold(true);
   tP.setFont(tFont);
   tP.setPen(QColor("#131519"));
   tP.drawText(QRect(38, 6, 24, 22), Qt::AlignCenter, aModel.mCount ? QString::number(aModel.mCount) : QString("±"));
   tP.end();
   return QIcon(tImage);
}
} // namespace ColorMapper

// UNCLASSIFIED
