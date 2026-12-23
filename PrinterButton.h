#pragma once
#include "PrinterTarget.h"
#include <QPainter>
#include <QPushButton>

/** The entire printer card is a single keyboard-accessible action. */
class PrinterButton : public QPushButton
{
  QPixmap mPhoto;
  QString mName, mCaption;

public:
  explicit PrinterButton(QWidget *aParent) : QPushButton(aParent)
  {
    setObjectName("printerTarget");
    setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Fixed);
    setFixedHeight(100);
    setCursor(Qt::PointingHandCursor);
    setFocusPolicy(Qt::StrongFocus);
    setPrinter(false,QString(),QString(),false);
  }

  void setPrinter(bool aReady, const QString &aName, const QString &aPreset, bool aOriginal)
  {
    setEnabled(aReady);
    mName = aReady ? aName : "Open a 3MF to choose a printer";
    mCaption = aOriginal ? "TARGET PRINTER   /   ORIGINAL" : "TARGET PRINTER";
    mPhoto = aPreset.isEmpty() ? QPixmap() : QPixmap(PrinterTarget::image(aPreset));
    setAccessibleName("Change target printer: " + mName);
    setToolTip(aReady ? mName + "\nClick to change the printer in the saved copy" : mName);
    update();
  }

protected:
  void paintEvent(QPaintEvent *) override
  {
    QPainter tPainter(this);
    tPainter.setRenderHint(QPainter::Antialiasing);
    tPainter.setRenderHint(QPainter::SmoothPixmapTransform);
    const bool tHot = isEnabled() && (isDown() || underMouse() || hasFocus());
    const QColor tAccent(isEnabled() ? "#ff893b" : "#888b92");
    tPainter.setPen(QPen(tAccent,tHot ? 3 : 1));
    tPainter.setBrush(QColor(tHot ? "#422d23" : "#24262b"));
    tPainter.drawRoundedRect(rect().adjusted(2,2,-2,-2),12,12);
    const QRect tTile(10,10,100,height()-20);
    tPainter.setPen(Qt::NoPen);
    tPainter.setBrush(QColor("#f6f7f9"));
    tPainter.drawRoundedRect(tTile,8,8);
    if (!mPhoto.isNull())
    {
      QRect tPhoto(QPoint(),mPhoto.size().scaled(tTile.size()-QSize(6,6),Qt::KeepAspectRatio));
      tPhoto.moveCenter(tTile.center());
      tPainter.drawPixmap(tPhoto,mPhoto);
    }
    else
    {
      // A generic printer avoids showing an unrelated machine for custom profiles.
      tPainter.setBrush(Qt::NoBrush);
      tPainter.setPen(QPen(QColor("#3c424b"),4,Qt::SolidLine,Qt::RoundCap));
      tPainter.drawRoundedRect(36,24,48,52,4,4);
      tPainter.drawLine(37,38,82,38);
      tPainter.drawLine(45,67,75,67);
      tPainter.setPen(Qt::NoPen);
      tPainter.setBrush(tAccent);
      tPainter.drawRoundedRect(52,32,16,15,3,3);
      tPainter.drawRect(57,47,6,5);
    }
    const int tWidth = qMax(0,width()-140);
    QFont tFont = font();
    tFont.setBold(true);
    tFont.setPixelSize(12);
    tPainter.setFont(tFont);
    tPainter.setPen(tAccent);
    tPainter.drawText(124,11,tWidth,19,Qt::AlignVCenter,
                      tPainter.fontMetrics().elidedText(mCaption,Qt::ElideRight,tWidth));
    tFont.setPixelSize(16);
    tPainter.setFont(tFont);
    tPainter.setPen(QColor("#fafafa"));
    tPainter.drawText(124,30,tWidth,26,Qt::AlignVCenter,
                      tPainter.fontMetrics().elidedText(mName,Qt::ElideMiddle,tWidth));
    if (isEnabled())
    {
      const QRect tAction(124,60,qMin(tWidth,153),28);
      tPainter.setPen(Qt::NoPen);
      tPainter.setBrush(QColor(tHot ? "#ffae70" : "#ff893b"));
      tPainter.drawRoundedRect(tAction,6,6);
      tFont.setPixelSize(13);
      tPainter.setFont(tFont);
      tPainter.setPen(QColor("#17191c"));
      tPainter.drawText(tAction,Qt::AlignCenter,"Change printer  ›");
    }
  }
};
