// UNCLASSIFIED
// Copyright (c) 2026 Salt City Software
//------------------------------------------------------------------------------
/**
 * @file PrinterButton.cpp
 * @brief Show the current target and provide a printer picker shortcut.
 * @date 2026-12-25
 *
 * @details The visible identity may come from the input project or from an explicit profile choice.
 *    The button distinguishes these cases.
 *
 * @param None. Inputs are documented on the individual functions.
 *
 * @return No file-level return value.
 */
//------------------------------------------------------------------------------

#include "PrinterButton.hpp"

namespace ColorMapper
{
//------------------------------------------------------------------------------
/**
 * @brief Initialize PrinterButton for displaying the printer target.
 *
 * @details The parent supplies the active profile and handles the click that opens the target picker.
 *
 * @param aParent Owning Qt widget.
 *
 * @return No value is returned by a constructor.
 */
//------------------------------------------------------------------------------
PrinterButton::PrinterButton(QWidget *aParent) : QPushButton(aParent)
{
   setObjectName("printerTarget");
   setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
   setFixedHeight(76);
   setCursor(Qt::PointingHandCursor);
   setFocusPolicy(Qt::StrongFocus);
   setPrinter(false, QString(), QString(), false);
}

//------------------------------------------------------------------------------
/**
 * @brief Update the visible printer image and description.
 *
 * @details Inherited and explicitly selected presets have different labels even if they share a
 *    photograph.
 *
 * @param aReady Whether a preset is available.
 * @param aName Printer name or preset ID.
 * @param aPreset Printer preset identifier.
 * @param aOriginal Original project value.
 *
 * @return None.
 */
//------------------------------------------------------------------------------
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

//------------------------------------------------------------------------------
/**
 * @brief Draw the visible area requested by Qt.
 *
 * @details Leave room for the selection indicator when fitting the printer image and text.
 *
 * @param 1 Qt event supplied by the widget framework.
 *
 * @return None.
 */
//------------------------------------------------------------------------------
void PrinterButton::paintEvent(QPaintEvent *)
{
   // Use widget coordinates for this paint pass.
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
   // Keep text inside the area left by the printer image.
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
