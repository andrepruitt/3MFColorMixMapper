// UNCLASSIFIED
// Copyright (c) 2026 Salt City Software
/** @file PrinterButton.cpp */

#include "PrinterButton.hpp"

namespace ColorMapper
{
PrinterButton::PrinterButton(QWidget *aParent) : QPushButton(aParent)
{
   setObjectName("printerTarget");
   setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
   setFixedHeight(76);
   setCursor(Qt::PointingHandCursor);
   setFocusPolicy(Qt::StrongFocus);
   setPrinter(false, QString(), QString(), false);
}

void PrinterButton::setPrinter(bool aReady, const QString &aName, const QString &aPreset, bool aOriginal)
{
   setEnabled(aReady);
   mName = aReady ? aName : "Open a model to choose a printer";
   mCaption = aOriginal ? "TARGET PRINTER   /   ORIGINAL" : "TARGET PRINTER";
   mPhoto = aPreset.isEmpty() ? QPixmap() : QPixmap(PrinterTarget::image(aPreset));
   setAccessibleName("Change target printer: " + mName);
   setToolTip(aReady ? mName + "\nClick to change the printer in the saved copy" : mName);
   update();
}

void PrinterButton::paintEvent(QPaintEvent *)
{
   QPainter tPainter(this);
   tPainter.setRenderHint(QPainter::Antialiasing);
   tPainter.setRenderHint(QPainter::SmoothPixmapTransform);
   const bool tHot = isEnabled() && (isDown() || underMouse() || hasFocus());
   const QColor tAccent(isEnabled() ? "#ff893b" : "#888b92");
   tPainter.setPen(QPen(tHot ? tAccent : QColor("#5e6065"), tHot ? 2 : 1));
   tPainter.setBrush(QColor(tHot ? "#422d23" : "#24262b"));
   tPainter.drawRoundedRect(rect().adjusted(2, 2, -2, -2), 12, 12);
   const QRect tTile(9, 6, 86, height() - 12);
   tPainter.setPen(Qt::NoPen);
   tPainter.setBrush(QColor("#24262b"));
   tPainter.drawRoundedRect(tTile, 8, 8);
   if (!mPhoto.isNull())
   {
      QRect tPhoto(QPoint(), mPhoto.size().scaled(tTile.size() - QSize(6, 6), Qt::KeepAspectRatio));
      tPhoto.moveCenter(tTile.center());
      tPainter.drawPixmap(tPhoto, mPhoto);
   }
   else
   {
      // A generic printer avoids showing an unrelated machine for custom profiles.
      tPainter.setBrush(Qt::NoBrush);
      tPainter.setPen(QPen(QColor("#aeb1b6"), 4, Qt::SolidLine, Qt::RoundCap));
      tPainter.drawRoundedRect(27, 14, 48, 46, 4, 4);
      tPainter.drawLine(27, 24, 75, 24);
      tPainter.drawLine(34, 54, 68, 54);
      tPainter.setPen(Qt::NoPen);
      tPainter.setBrush(tAccent);
      tPainter.drawRoundedRect(43, 22, 16, 15, 3, 3);
      tPainter.drawRect(48, 37, 6, 5);
   }
   const int tWidth = qMax(0, width() - 140);
   QFont tFont = font();
   tFont.setBold(true);
   tFont.setPixelSize(18);
   tPainter.setFont(tFont);
   tPainter.setPen(Qt::white);
   const bool tIndx = mName.startsWith("Prusa CORE One INDX ");
   const QString tLabel = tIndx ? "Prusa CORE One" : mName;
   tPainter.drawText(102, 10, tWidth, 28, Qt::AlignVCenter,
                     tPainter.fontMetrics().elidedText(tLabel, Qt::ElideMiddle, tWidth));
   tFont.setPixelSize(14);
   tFont.setBold(false);
   tPainter.setFont(tFont);
   tPainter.setPen(QColor("#c8c9ce"));
   const QString tDetail = tIndx ? mName.mid(15).replace("T HF", "  ·  HF ").replace(" nozzle", " mm")
                           : mCaption.contains("ORIGINAL") ? "Original target  ·  Change printer"
                                                           : "Change printer or nozzle";
   tPainter.drawText(102, 39, tWidth, 24, Qt::AlignVCenter,
                     tPainter.fontMetrics().elidedText(tDetail, Qt::ElideRight, tWidth));
   tPainter.setPen(QPen(Qt::white, 2));
   tPainter.drawPolyline(QPolygon() << QPoint(width() - 30, 34) << QPoint(width() - 23, 41)
                                    << QPoint(width() - 16, 34));
}
} // namespace ColorMapper

// UNCLASSIFIED
