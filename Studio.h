#pragma once
#include <QIcon>
#include <QPainter>
#include <QPainterPath>
#include <QPushButton>
#include <QScrollArea>
#include <QComboBox>
#include "ColorMix.h"
#include <QHelpEvent>
#include <QToolTip>
#include <QVariant>
#include <QWheelEvent>
#include <QResizeEvent>

namespace Studio
{
enum Glyph { Logo, Folder, Save, Undo, Redo, Orbit, Pan, Zoom, Expand, Reset, Match, Edit, Cube, Check };

/** Draw at double resolution for high-density laptop screens. */
inline QIcon icon(Glyph g)
{
  QPixmap pix(56, 56);
  pix.fill(Qt::transparent);
  QPainter p(&pix);
  p.scale(2, 2);
  p.setRenderHint(QPainter::Antialiasing);
  p.setPen(QPen(Qt::white, 1.8, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
  if (g == Redo)
  {
    p.translate(28, 0);
    p.scale(-1, 1);
  }
  switch (g)
  {
  case Logo:
    p.setPen(Qt::NoPen);
    p.setBrush(QColor("#ff6900"));
    for (int i = 2; i >= 0; --i)
    {
      p.setPen(QPen(QColor("#161619"), 1.6));
      p.drawPolygon(QPolygon() << QPoint(0,9+i*5) << QPoint(14,1+i*5)
                               << QPoint(28,9+i*5) << QPoint(14,17+i*5));
    }
    break;
  case Folder:
    p.drawPolyline(QPolygon() << QPoint(3,11) << QPoint(3,6) << QPoint(10,6)
                               << QPoint(13,9) << QPoint(23,9) << QPoint(23,11));
    p.drawRoundedRect(3,11,22,12,2,2);
    break;
  case Save:
    p.drawLine(14,2,14,18);
    p.drawPolyline(QPolygon() << QPoint(8,12) << QPoint(14,18) << QPoint(20,12));
    p.drawPolyline(QPolygon() << QPoint(4,17) << QPoint(4,24) << QPoint(24,24) << QPoint(24,17));
    break;
  case Undo: case Redo:
    p.drawPolyline(QPolygon() << QPoint(10,3) << QPoint(4,9) << QPoint(10,15));
    p.drawLine(4,9,17,9);
    p.drawArc(10,9,14,14,-90*16,180*16);
    p.drawLine(17,23,12,23);
    break;
  case Orbit:
    p.drawArc(2,7,24,14,15*16,145*16);
    p.drawArc(2,7,24,14,195*16,145*16);
    p.drawPolyline(QPolygon() << QPoint(21,12) << QPoint(26,12) << QPoint(25,7));
    p.drawPolyline(QPolygon() << QPoint(7,16) << QPoint(2,16) << QPoint(3,21));
    break;
  case Pan:
    for (int i = 0; i < 4; ++i)
    {
      p.drawLine(14,14,14,3);
      p.drawPolyline(QPolygon() << QPoint(10,7) << QPoint(14,3) << QPoint(18,7));
      p.translate(14,14); p.rotate(90); p.translate(-14,-14);
    }
    break;
  case Zoom:
    p.drawEllipse(3,3,16,16); p.drawLine(17,17,25,25);
    p.drawLine(7,11,15,11); p.drawLine(11,7,11,15);
    break;
  case Expand:
    for (int i = 0; i < 4; ++i)
    {
      p.drawPolyline(QPolygon() << QPoint(4,11) << QPoint(4,4) << QPoint(11,4));
      p.translate(14,14); p.rotate(90); p.translate(-14,-14);
    }
    break;
  case Reset:
    p.drawArc(4,4,20,20,130*16,309*16);
    p.drawPolyline(QPolygon() << QPoint(14,1) << QPoint(10,5) << QPoint(14,9));
    break;
  case Match:
    p.drawPolygon(QPolygon() << QPoint(3,22) << QPoint(15,10) << QPoint(18,13) << QPoint(6,25));
    p.drawLine(19,2,19,8); p.drawLine(16,5,22,5);
    p.drawLine(6,6,6,10); p.drawLine(4,8,8,8);
    p.drawLine(22,16,22,22); p.drawLine(19,19,25,19);
    break;
  case Edit:
    p.drawPolygon(QPolygon() << QPoint(4,24) << QPoint(6,17) << QPoint(19,4) << QPoint(24,9) << QPoint(11,22));
    p.drawLine(16,7,21,12);
    break;
  case Cube:
    p.drawPolygon(QPolygon() << QPoint(14,2) << QPoint(25,8) << QPoint(25,20) << QPoint(14,26)
                             << QPoint(3,20) << QPoint(3,8));
    p.drawPolyline(QPolygon() << QPoint(3,8) << QPoint(14,14) << QPoint(25,8));
    p.drawLine(14,14,14,26);
    break;
  case Check:
    p.setBrush(QColor("#f56200")); p.setPen(Qt::NoPen); p.drawEllipse(1,1,26,26);
    p.setPen(QPen(Qt::white,2));
    p.drawPolyline(QPolygon() << QPoint(7,14) << QPoint(12,19) << QPoint(21,9));
    break;
  }
  p.end();
  return QIcon(pix);
}

/** Approximate labels only. Matching and export keep the exact RGB values. */
inline QString colorName(const QColor &aColor)
{
  struct Sample { const char *rgb; const char *name; };
  static const Sample tSamples[] = {
    {"#171719","Black"}, {"#444649","Charcoal"}, {"#85888c","Gray"},
    {"#cccccc","Silver"}, {"#f7f7f7","White"}, {"#f7e6bd","Cream"},
    {"#8c1e32","Maroon"}, {"#db2226","Red"}, {"#ff765e","Coral"},
    {"#ff700c","Orange"}, {"#f8ce18","Yellow"}, {"#fff319","Yellow"},
    {"#ba851a","Gold"}, {"#9fe327","Lime"}, {"#208c48","Green"},
    {"#18cb49","Green"}, {"#22613e","Forest"}, {"#168482","Teal"},
    {"#19dfef","Cyan"}, {"#89c8ff","Sky blue"}, {"#173a5d","Navy"},
    {"#101682","Navy"}, {"#0072b8","Blue"}, {"#3456ff","Blue"},
    {"#0000ff","Blue"}, {"#8d3bcc","Purple"}, {"#c8a7f0","Lilac"},
    {"#ef18d2","Magenta"}, {"#fd8ab7","Pink"}, {"#975432","Brown"},
    {"#67412d","Brown"}, {"#d9b88a","Tan"}
  };
  static const Palette tPalette = []() {
    Palette tResult;
    int tId = 0;
    for (const Sample &tSample : tSamples)
      tResult[++tId] = QColor(tSample.rgb);
    return tResult;
  }();
  const int tIndex = Project::nearestTool(aColor,tPalette);
  return tIndex ? QString::fromLatin1(tSamples[tIndex-1].name) : QString("Unknown");
}

/** Show relative recipe weights as shares. Gradient stops describe height instead. */
inline QString mixTip(const QJsonObject &aMix, const Palette &aColors, int aVirtual,
                      int aTool, const QColor &aColor, bool aOriginal = false)
{
  const QJsonArray tParts = aMix.value("components").toArray();
  const bool tGradient = ColorMix::gradient(aMix);
  double tTotal = 0;
  for (const QJsonValue &tPart : tParts)
    tTotal += tPart.toObject().value("ratio").toDouble();
  if (tParts.isEmpty() || (!tGradient && tTotal <= 0))
    return QString();
  QStringList tLines;
  tLines << QString("%1 V%2 (T%3)  ·  %4  %5")
      .arg(aOriginal ? "Original" : "Printer").arg(aVirtual).arg(aTool)
      .arg(colorName(aColor),aColor.name().toUpper());
  if (tGradient)
    tLines << "Gradient stops (% of gradient height)";
  for (const QJsonValue &tValue : tParts)
  {
    const QJsonObject tPart = tValue.toObject();
    const int tId = tPart.value("extruder").toInt();
    const QColor tColor = aColors.value(tId);
    const double tFraction = tGradient ? tPart.value("position").toDouble()
                                       : tPart.value("ratio").toDouble()/tTotal;
    QString tPercent = QString::number(100*tFraction,'f',2);
    while (tPercent.endsWith('0'))
      tPercent.chop(1);
    if (tPercent.endsWith('.'))
      tPercent.chop(1);
    tLines << QString("T%1  %2  %3    %4%").arg(tId).arg(colorName(tColor),
        tColor.isValid() ? tColor.name().toUpper() : QString(),tPercent);
  }
  return tLines.join('\n');
}


/** Paint the whole tile as one keyboard-accessible button. The pencil is
 * a separate control so editing a color never triggers an assignment. */
class SpoolButton : public QPushButton
{
public:
  explicit SpoolButton(QWidget *aParent) : QPushButton(aParent) {}
protected:
  void paintEvent(QPaintEvent *) override
  {
    QPainter tPainter(this);
    tPainter.setRenderHint(QPainter::Antialiasing);
    const bool tActive = isChecked() || property("linked").toBool();
    const bool tHover = underMouse() || hasFocus();
    tPainter.setPen(QPen(QColor(tActive ? "#ff7613" : tHover ? "#ffc38c" : "#606165"),
                         tActive ? 3 : 1));
    tPainter.setBrush(QColor(isDown() ? "#52301a" : tHover ? "#292a2e" : "#1a1b1e"));
    tPainter.drawRoundedRect(rect().adjusted(2,2,-2,-2),10,10);
    const QRect tArt = rect().adjusted(10,12,-10,-33);
    icon().paint(&tPainter,tArt,Qt::AlignCenter);
    QFont tFont = font();
    tFont.setPixelSize(width() < 138 ? 13 : 17);
    tPainter.setFont(tFont);
    tPainter.setPen(Qt::white);
    tPainter.drawText(QRect(4,height()-32,width()-8,25),Qt::AlignCenter,
                      tPainter.fontMetrics().elidedText(text(),Qt::ElideRight,width()-8));
    if (tActive)
    {
      static const QIcon tCheck = Studio::icon(Check);
      tCheck.paint(&tPainter,width()-30,5,25,25);
    }
  }
};

/** The number and name select a source. The swatch owns its mouse events
 * so a color edit cannot also toggle the source or arm a spool assignment. */
class SourceButton : public QPushButton
{
  QPushButton *mSwatch;

  QString sourceLabel() const
  {
    return property("virtualName").isValid() ? property("virtualName").toString()
                                             : property("number").toString();
  }

  int numberWidth() const
  {
    return qMax(28,fontMetrics().horizontalAdvance(sourceLabel())+8);
  }

public:
  explicit SourceButton(QWidget *aParent) : QPushButton(aParent), mSwatch(new QPushButton(this))
  {
    mSwatch->setObjectName("sourceSwatch");
    mSwatch->setCursor(Qt::PointingHandCursor);
    mSwatch->setStyleSheet("QPushButton {padding:0; border:none; background:transparent;}"
                           "QPushButton:hover, QPushButton:focus {background:#56585b; border-radius:20px;}");
  }

  QPushButton *swatch() const { return mSwatch; }

protected:
  void resizeEvent(QResizeEvent *aEvent) override
  {
    QPushButton::resizeEvent(aEvent);
    const int tSize = qMin(44,height()-4);
    mSwatch->setGeometry(numberWidth()+5,(height()-tSize)/2,tSize,tSize);
    mSwatch->setIconSize(QSize(tSize,tSize));
  }

  void paintEvent(QPaintEvent *) override
  {
    QPainter tPainter(this);
    tPainter.setRenderHint(QPainter::Antialiasing);
    tPainter.setPen(underMouse() || hasFocus() ? QColor("#ffab67") : QColor(Qt::white));
    tPainter.drawText(QRect(0,0,numberWidth(),height()),Qt::AlignCenter,sourceLabel());
    const QRect tLabel = rect().adjusted(mSwatch->geometry().right()+12,0,0,0);
    tPainter.drawText(tLabel,Qt::AlignLeft|Qt::AlignVCenter,
                      fontMetrics().elidedText(text(),Qt::ElideRight,tLabel.width()));
  }
};

/** Scrolling the strip must never silently reassign a source. */
class Destination : public QComboBox
{
public:
  using QComboBox::QComboBox;
protected:
  // A blocked index change on undo must still show the current item's recipe.
  bool event(QEvent *aEvent) override
  {
    if (aEvent->type() == QEvent::ToolTip && currentData(Qt::ToolTipRole).isValid())
    {
      QHelpEvent *tHelp = static_cast<QHelpEvent *>(aEvent);
      QToolTip::showText(tHelp->globalPos(),currentData(Qt::ToolTipRole).toString(),this);
      return true;
    }
    return QComboBox::event(aEvent);
  }

  void wheelEvent(QWheelEvent *event) override { event->ignore(); }

  /** Keep a visible affordance even with platform styles that omit the arrow. */
  void paintEvent(QPaintEvent *aEvent) override
  {
    QComboBox::paintEvent(aEvent);
    QPainter tPainter(this);
    tPainter.setRenderHint(QPainter::Antialiasing);
    tPainter.setPen(QPen(QColor("#eeeeee"),2,Qt::SolidLine,
                         Qt::RoundCap,Qt::RoundJoin));
    tPainter.translate(width()-17,height()/2);
    tPainter.drawPolyline(QPolygon() << QPoint(-6,-3) << QPoint(0,3) << QPoint(6,-3));
  }
};

}

#include <QButtonGroup>
#include <QHBoxLayout>
#include <QLabel>
namespace Studio
{
/** Tint only the wound filament. Preserve highlights and the neutral flanges. */
inline QIcon spool(const QColor &color)
{
  static const QImage base = QImage(":/studio/Spool.png").convertToFormat(QImage::Format_ARGB32);
  QImage copy = base;
  for (int y = 0; y < copy.height(); ++y)
  {
    QRgb *row = reinterpret_cast<QRgb *>(copy.scanLine(y));
    for (int x = 0; x < copy.width(); ++x)
    {
      QRgb pixel = row[x];
      if (qRed(pixel) - qBlue(pixel) < 16)
        continue;
      const int shine = qBlue(pixel);
      const int light = qRed(pixel) - shine;
      row[x] = qRgba(shine + light * color.red() / 255, shine + light * color.green() / 255,
                     shine + light * color.blue() / 255, qAlpha(pixel));
    }
  }
  return QIcon(QPixmap::fromImage(copy));
}

inline QIcon sphere(QColor color)
{
  if (!color.isValid())
    color = Qt::gray;
  QPixmap pix(80,80);
  pix.fill(Qt::transparent);
  QPainter p(&pix);
  p.setRenderHint(QPainter::Antialiasing);
  QRadialGradient gradient(25,18,61);
  gradient.setColorAt(0, color.lighter(150));
  gradient.setColorAt(.45, color);
  gradient.setColorAt(1, color.darker(210));
  p.setPen(Qt::NoPen);
  p.setBrush(gradient);
  p.drawEllipse(2,2,76,76);
  p.end();
  return QIcon(pix);
}

inline QPushButton *action(QHBoxLayout *layout, Glyph glyph, const QString &tip,
                           const QString &text = QString())
{
  QPushButton *button = new QPushButton(icon(glyph), text);
  button->setIconSize(QSize(24,24));
  button->setToolTip(tip);
  button->setAccessibleName(tip);
  button->setCursor(Qt::PointingHandCursor);
  layout->addWidget(button);
  return button;
}

inline void pairButtons(QWidget *parent, QPushButton *first, QPushButton *second)
{
  QButtonGroup *group = new QButtonGroup(parent);
  first->setCheckable(true);
  second->setCheckable(true);
  group->addButton(first);
  group->addButton(second);
  first->setChecked(true);
}

inline QString theme()
{
  return QStringLiteral(R"(
    #body, #panel, #strip, #spools, QScrollArea, QScrollArea > QWidget { background:#131416; }
    QLabel,QPushButton,QLineEdit,QComboBox { color:#fafafa; font-size:15px; }
    QLineEdit { background:transparent; border:none; font-weight:bold; font-size:18px; }
    QPushButton,QComboBox { background:transparent; border:1px solid transparent;
      border-radius:8px; padding:6px 12px; font-weight:bold; }
    QPushButton:disabled { color:#777; }
    QPushButton:checked, #save:enabled { background:#df5800; }
    QPushButton:hover, QComboBox:hover, QPushButton:focus, QComboBox:focus { border-color:#ff7818; background:#363739; }
    #save:hover { background:#fa6b09; }
    #match, #manageProfiles { border-color:#aaa; }
    #manageProfiles { padding-right:22px; }
    QComboBox { padding:5px 2px; font-size:14px; }
    QComboBox QAbstractItemView { background:#222327; color:white; selection-background-color:#bc5007; }
    #nav { background:rgba(27,27,29,235); border:1px solid #767676; border-radius:22px; }
    #nav QPushButton { padding:5px 12px; border-radius:16px; }
    #nav QPushButton:checked { background:#444; }
    #mapping, #rack { background:#151618; border:1px solid #525356; border-radius:10px; }
    #title { font-size:23px; font-weight:bold; }
    #profile { background:#292a2d; border:1px solid #66686d; padding:4px 8px; font-size:16px; }
    #profile:hover, #profile:focus { border-color:#ff7818; }
    #prompt { font-size:18px; font-weight:bold; }
    #columns { background:#303134; border-radius:6px; }
    #columns QLabel, #count { font-size:16px; font-weight:bold; }
    #card { border:2px solid transparent; border-bottom:1px solid #515256; }
    #card:hover { background:#222327; }
    #card QPushButton, #rack #pencil { padding:1px; font-size:18px; }
    #card QComboBox { background:#292a2d; border:1px solid #66686d; padding:5px 8px; font-size:16px; }
    #card QComboBox::drop-down { border:none; width:30px; }
    #card QComboBox::down-arrow { image:none; }
    #card QComboBox:hover, #card QComboBox:focus { border-color:#ff7818; }
    #controls QPushButton { padding:6px 8px; font-size:14px; }
    #controls { border-top:1px solid #525356; }
    QScrollBar:vertical { background:#18191a; width:10px; }
    QScrollBar::handle:vertical { background:#69696c; border-radius:5px; min-height:30px; }
    QScrollBar::add-line:vertical,QScrollBar::sub-line:vertical { height:0; }
    QSplitter::handle { background:#45464a; }
    QSplitter::handle:hover { background:#ff6700; }
    QScrollBar:horizontal { background:#18191a; height:10px; }
    QScrollBar::handle:horizontal { background:#69696c; border-radius:5px; min-width:30px; }
    QScrollBar::add-line:horizontal,QScrollBar::sub-line:horizontal { width:0; }
  )");
}
}
