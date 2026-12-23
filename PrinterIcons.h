#pragma once
#include "PrinterProfiles.h"
#include <QIcon>
#include <QPainter>
#include <QPixmap>

/** Draw equipment silhouettes and the input count at double resolution. */
inline QIcon printerIcon(const PrinterPreset &aModel)
{
  QPixmap tImage(126,68);
  tImage.fill(Qt::transparent);
  QPainter p(&tImage);
  p.scale(2,2);
  p.setRenderHint(QPainter::Antialiasing);
  const QColor tAccent(aModel.shape == PrinterPreset::Cabinet ? "#62c4fe" :
                       aModel.shape == PrinterPreset::Lite || aModel.shape == PrinterPreset::Feeder
                       ? "#55d594" : "#ff812a");
  p.setPen(QPen(QColor("#eceff4"),1.5,Qt::SolidLine,Qt::RoundCap,Qt::RoundJoin));
  if (aModel.shape == PrinterPreset::Custom)
  {
    for (int i = 0; i < 3; ++i)
    {
      p.drawLine(5,8+i*9,30,8+i*9);
      p.setBrush(tAccent);
      p.drawEllipse(QPoint(i == 1 ? 23 : 11,8+i*9),3,3);
    }
  }
  else if (aModel.shape == PrinterPreset::Lite)
  {
    p.drawLine(17,7,17,30);
    p.drawLine(6,31,28,31);
    p.setBrush(tAccent);
    for (int x : {10,24})
      for (int y : {8,21})
        p.drawEllipse(QPoint(x,y),5,5);
  }
  else
  {
    const bool tFeed = aModel.shape == PrinterPreset::Feeder ||
                       aModel.shape == PrinterPreset::Cabinet;
    const int tTop = tFeed ? 13 : 4;
    p.drawRoundedRect(3,tTop,28,29-tTop,tFeed ? 4 : 1,tFeed ? 4 : 1);
    p.drawLine(6,25,28,25);
    p.setPen(Qt::NoPen);
    p.setBrush(tAccent);
    if (tFeed)
    {
      for (int i = 0; i < 4; ++i)
        p.drawRoundedRect(6+6*i,16,4,8,1,1);
      const int tMarks = qMin(4,(aModel.count+3)/4);
      for (int i = 0; i < tMarks; ++i)
        p.drawRoundedRect(5+6*i,7,5,3,1,1);
    }
    else if (aModel.shape == PrinterPreset::OpenFrame)
    {
      p.drawRect(4,12,26,2);
      p.drawRect(14,11,7,7);
      for (int i = 0; i < aModel.count; ++i)
        p.drawRect(6+i*5,2,3,5);
    }
    else
    {
      for (int i = 0; i < aModel.count; ++i)
        p.drawRect(QRectF(6+i*23.0/aModel.count,7,21.0/aModel.count-1,6));
      p.drawRect(12,19,10,5);
    }
  }
  p.setPen(Qt::NoPen);
  p.setBrush(tAccent);
  p.drawRoundedRect(38,6,24,22,6,6);
  QFont tFont = p.font();
  tFont.setPixelSize(13);
  tFont.setBold(true);
  p.setFont(tFont);
  p.setPen(QColor("#131519"));
  p.drawText(QRect(38,6,24,22), Qt::AlignCenter,
             aModel.count ? QString::number(aModel.count) : QString("±"));
  p.end();
  return QIcon(tImage);
}
