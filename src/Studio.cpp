// UNCLASSIFIED
// Copyright (c) 2026 Salt City Software
//------------------------------------------------------------------------------
/**
 * @file Studio.cpp
 * @brief Provide shared artwork, color labels and widget styling.
 * @date 2026-12-25
 *
 * @details The mapping controls and previews share a visual vocabulary so a color or tool is
 *    recognizable across workflow steps.
 *
 * @param None. Inputs are documented on the individual functions.
 *
 * @return No file-level return value.
 */
//------------------------------------------------------------------------------

#include "Studio.hpp"

namespace ColorMapper
{
namespace Studio
{
//------------------------------------------------------------------------------
/**
 * @brief Draw at double resolution for high-density laptop screens.
 *
 * @details Glyphs share a coordinate frame so they align in the action bar.
 *
 * @param aG Icon glyph.
 *
 * @return Rendered toolbar glyph.
 */
//------------------------------------------------------------------------------
QIcon icon(Glyph aG)
{
   QPixmap tPix(56, 56);
   tPix.fill(Qt::transparent);
   QPainter tP(&tPix);
   tP.scale(2, 2);
   tP.setRenderHint(QPainter::Antialiasing);
   tP.setPen(QPen(Qt::white, 1.8, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
   if (aG == Redo)
   {
      tP.translate(28, 0);
      tP.scale(-1, 1);
   }
   // Draw each glyph in the same coordinate frame so button icons align.
   switch (aG)
   {
      case Logo:
         tP.setPen(Qt::NoPen);
         tP.setBrush(QColor("#ff6900"));
         for (int tI = 2; tI >= 0; --tI)
         {
            tP.setPen(QPen(QColor("#161619"), 1.6));
            tP.drawPolygon(QPolygon() << QPoint(0, 9 + tI * 5) << QPoint(14, 1 + tI * 5) << QPoint(28, 9 + tI * 5)
                                      << QPoint(14, 17 + tI * 5));
         }
         break;
      case Folder:
         tP.drawPolyline(QPolygon() << QPoint(3, 11) << QPoint(3, 6) << QPoint(10, 6) << QPoint(13, 9) << QPoint(23, 9)
                                    << QPoint(23, 11));
         tP.drawRoundedRect(3, 11, 22, 12, 2, 2);
         break;
      case Save:
         tP.drawLine(14, 2, 14, 18);
         tP.drawPolyline(QPolygon() << QPoint(8, 12) << QPoint(14, 18) << QPoint(20, 12));
         tP.drawPolyline(QPolygon() << QPoint(4, 17) << QPoint(4, 24) << QPoint(24, 24) << QPoint(24, 17));
         break;
      case Undo:
      case Redo:
         tP.drawPolyline(QPolygon() << QPoint(10, 3) << QPoint(4, 9) << QPoint(10, 15));
         tP.drawLine(4, 9, 17, 9);
         tP.drawArc(10, 9, 14, 14, -90 * 16, 180 * 16);
         tP.drawLine(17, 23, 12, 23);
         break;
      case Orbit:
         tP.drawArc(2, 7, 24, 14, 15 * 16, 145 * 16);
         tP.drawArc(2, 7, 24, 14, 195 * 16, 145 * 16);
         tP.drawPolyline(QPolygon() << QPoint(21, 12) << QPoint(26, 12) << QPoint(25, 7));
         tP.drawPolyline(QPolygon() << QPoint(7, 16) << QPoint(2, 16) << QPoint(3, 21));
         break;
      case Pan:
         for (int tI = 0; tI < 4; ++tI)
         {
            tP.drawLine(14, 14, 14, 3);
            tP.drawPolyline(QPolygon() << QPoint(10, 7) << QPoint(14, 3) << QPoint(18, 7));
            tP.translate(14, 14);
            tP.rotate(90);
            tP.translate(-14, -14);
         }
         break;
      case Zoom:
         tP.drawEllipse(3, 3, 16, 16);
         tP.drawLine(17, 17, 25, 25);
         tP.drawLine(7, 11, 15, 11);
         tP.drawLine(11, 7, 11, 15);
         break;
      case Expand:
         for (int tI = 0; tI < 4; ++tI)
         {
            tP.drawPolyline(QPolygon() << QPoint(4, 11) << QPoint(4, 4) << QPoint(11, 4));
            tP.translate(14, 14);
            tP.rotate(90);
            tP.translate(-14, -14);
         }
         break;
      case Reset:
         tP.drawArc(4, 4, 20, 20, 130 * 16, 309 * 16);
         tP.drawPolyline(QPolygon() << QPoint(14, 1) << QPoint(10, 5) << QPoint(14, 9));
         break;
      case Match:
         tP.drawPolygon(QPolygon() << QPoint(3, 22) << QPoint(15, 10) << QPoint(18, 13) << QPoint(6, 25));
         tP.drawLine(19, 2, 19, 8);
         tP.drawLine(16, 5, 22, 5);
         tP.drawLine(6, 6, 6, 10);
         tP.drawLine(4, 8, 8, 8);
         tP.drawLine(22, 16, 22, 22);
         tP.drawLine(19, 19, 25, 19);
         break;
      case Edit:
         tP.drawPolygon(QPolygon() << QPoint(4, 24) << QPoint(6, 17) << QPoint(19, 4) << QPoint(24, 9)
                                   << QPoint(11, 22));
         tP.drawLine(16, 7, 21, 12);
         break;
      case Cube:
         tP.drawPolygon(QPolygon() << QPoint(14, 2) << QPoint(25, 8) << QPoint(25, 20) << QPoint(14, 26)
                                   << QPoint(3, 20) << QPoint(3, 8));
         tP.drawPolyline(QPolygon() << QPoint(3, 8) << QPoint(14, 14) << QPoint(25, 8));
         tP.drawLine(14, 14, 14, 26);
         break;
      case Check:
         tP.setBrush(QColor("#f56200"));
         tP.setPen(Qt::NoPen);
         tP.drawEllipse(1, 1, 26, 26);
         tP.setPen(QPen(Qt::white, 2));
         tP.drawPolyline(QPolygon() << QPoint(7, 14) << QPoint(12, 19) << QPoint(21, 9));
         break;
   }
   tP.end();
   return QIcon(tPix);
}

//------------------------------------------------------------------------------
/**
 * @brief Approximate labels only.
 *
 * @details Matching and export keep the exact RGB values. The closest display name is descriptive
 *    only. The stored RGB value remains unchanged.
 *
 * @param aColor Filament RGB value.
 *
 * @return Human-readable color label.
 */
//------------------------------------------------------------------------------
QString colorName(const QColor &aColor)
{
   //------------------------------------------------------------------------------
   /**
    * @brief Reference swatch and its display name.
    *
    * @details The table provides names for display without replacing the original RGB swatch.
    *
    * @param None.
    *
    * @return Not applicable to a type declaration.
    */
   //------------------------------------------------------------------------------
   struct Sample
   {
      const char *mRgb;
      const char *mName;
   };
   static const Sample tSamples[] = {
       {"#171719", "Black"},  {"#444649", "Charcoal"}, {"#85888c", "Gray"},   {"#cccccc", "Silver"},
       {"#f7f7f7", "White"},  {"#f7e6bd", "Cream"},    {"#8c1e32", "Maroon"}, {"#db2226", "Red"},
       {"#ff765e", "Coral"},  {"#ff700c", "Orange"},   {"#f8ce18", "Yellow"}, {"#fff319", "Yellow"},
       {"#ba851a", "Gold"},   {"#9fe327", "Lime"},     {"#208c48", "Green"},  {"#18cb49", "Green"},
       {"#22613e", "Forest"}, {"#168482", "Teal"},     {"#19dfef", "Cyan"},   {"#89c8ff", "Sky blue"},
       {"#173a5d", "Navy"},   {"#101682", "Navy"},     {"#0072b8", "Blue"},   {"#3456ff", "Blue"},
       {"#0000ff", "Blue"},   {"#8d3bcc", "Purple"},   {"#c8a7f0", "Lilac"},  {"#ef18d2", "Magenta"},
       {"#fd8ab7", "Pink"},   {"#975432", "Brown"},    {"#67412d", "Brown"},  {"#d9b88a", "Tan"}};
   static const Palette tPalette = []()
   {
      Palette tResult;
      int tId = 0;
      for (const Sample &tSample : tSamples)
      {
         tResult[++tId] = QColor(tSample.mRgb);
      }
      return tResult;
   }();
   const int tIndex = Project::nearestTool(aColor, tPalette);
   return tIndex ? QString::fromLatin1(tSamples[tIndex - 1].mName) : QString("Unknown");
}

//------------------------------------------------------------------------------
/**
 * @brief Show relative recipe weights as shares.
 *
 * @details Gradient stops describe height instead. Component percentages refer to the printable recipe
 *    and the tool numbers of the supplied rack.
 *
 * @param aMix Blend recipe.
 * @param aColors Palette indexed by tool ID.
 * @param aVirtual Virtual slot number.
 * @param aTool One-based tool ID.
 * @param aColor Filament RGB value.
 * @param aOriginal Original project value.
 *
 * @return Blend components and their proportions.
 */
//------------------------------------------------------------------------------
QString mixTip(const QJsonObject &aMix, const Palette &aColors, int aVirtual, int aTool, const QColor &aColor,
               bool aOriginal)
{
   const QJsonArray tParts = aMix.value("components").toArray();
   const bool tGradient = ColorMix::gradient(aMix);
   double tTotal = 0;
   for (const QJsonValue &tPart : tParts)
   {
      tTotal += tPart.toObject().value("ratio").toDouble();
   }
   if (tParts.isEmpty() || (!tGradient && tTotal <= 0))
   {
      return QString();
   }
   QStringList tLines;
   tLines << QString("%1 V%2 (T%3)  ·  %4  %5")
                 .arg(aOriginal ? "Original" : "Printer")
                 .arg(aVirtual)
                 .arg(aTool)
                 .arg(colorName(aColor), aColor.name().toUpper());
   if (tGradient)
   {
      tLines << "Gradient stops (% of gradient height)";
   }
   // Display each component in the same tool numbering used by the recipe.
   for (const QJsonValue &tValue : tParts)
   {
      const QJsonObject tPart = tValue.toObject();
      const int tId = tPart.value("extruder").toInt();
      const QColor tColor = aColors.value(tId);
      const double tFraction =
          tGradient ? tPart.value("position").toDouble() : tPart.value("ratio").toDouble() / tTotal;
      QString tPercent = QString::number(100 * tFraction, 'f', 2);
      while (tPercent.endsWith('0'))
      {
         tPercent.chop(1);
      }
      if (tPercent.endsWith('.'))
      {
         tPercent.chop(1);
      }
      tLines << QString("T%1  %2  %3    %4%")
                    .arg(tId)
                    .arg(colorName(tColor), tColor.isValid() ? tColor.name().toUpper() : QString(), tPercent);
   }
   return tLines.join('\n');
}

//------------------------------------------------------------------------------
/**
 * @brief Tint only the wound filament.
 *
 * @details Preserve highlights and the neutral flanges. The spool illustration is keyed by the
 *    selected physical swatch.
 *
 * @param aColor Filament RGB value.
 *
 * @return Filament spool icon.
 */
//------------------------------------------------------------------------------
QIcon spool(const QColor &aColor)
{
   static const QImage tBase = QImage(":/studio/Spool.png").convertToFormat(QImage::Format_ARGB32);
   QImage tCopy = tBase;
   for (int tY = 0; tY < tCopy.height(); ++tY)
   {
      QRgb *tRow = reinterpret_cast<QRgb *>(tCopy.scanLine(tY));
      for (int tX = 0; tX < tCopy.width(); ++tX)
      {
         QRgb tPixel = tRow[tX];
         if (qRed(tPixel) - qBlue(tPixel) < 16)
         {
            continue;
         }
         const int tShine = qBlue(tPixel);
         const int tLight = qRed(tPixel) - tShine;
         tRow[tX] = qRgba(tShine + tLight * aColor.red() / 255, tShine + tLight * aColor.green() / 255,
                          tShine + tLight * aColor.blue() / 255, qAlpha(tPixel));
      }
   }
   return QIcon(QPixmap::fromImage(tCopy));
}

//------------------------------------------------------------------------------
/**
 * @brief Draw a shaded swatch for a destination menu entry.
 *
 * @details Highlights give the sample depth while the underlying RGB value remains available to the
 *    editor.
 *
 * @param aColor Filament RGB value.
 *
 * @return Shaded color icon for the destination menu.
 */
//------------------------------------------------------------------------------
QIcon sphere(QColor aColor)
{
   if (!aColor.isValid())
   {
      aColor = Qt::gray;
   }
   QPixmap tPix(80, 80);
   tPix.fill(Qt::transparent);
   QPainter tP(&tPix);
   tP.setRenderHint(QPainter::Antialiasing);
   QRadialGradient tGradient(25, 18, 61);
   tGradient.setColorAt(0, aColor.lighter(150));
   tGradient.setColorAt(.45, aColor);
   tGradient.setColorAt(1, aColor.darker(210));
   tP.setPen(Qt::NoPen);
   tP.setBrush(tGradient);
   tP.drawEllipse(2, 2, 76, 76);
   tP.end();
   return QIcon(tPix);
}

//------------------------------------------------------------------------------
/**
 * @brief Add a button with the requested glyph and help text to a toolbar.
 *
 * @details Use a shared button treatment for actions that appear in different panels.
 *
 * @param aLayout Destination toolbar layout.
 * @param aGlyph Icon glyph.
 * @param aTip Hover description.
 * @param aText Button caption.
 *
 * @return Toolbar button added to the supplied layout.
 */
//------------------------------------------------------------------------------
QPushButton *action(QHBoxLayout *aLayout, Glyph aGlyph, const QString &aTip, const QString &aText)
{
   QPushButton *tButton = new QPushButton(icon(aGlyph), aText);
   tButton->setIconSize(QSize(24, 24));
   tButton->setToolTip(aTip);
   tButton->setAccessibleName(aTip);
   tButton->setCursor(Qt::PointingHandCursor);
   aLayout->addWidget(tButton);
   return tButton;
}

//------------------------------------------------------------------------------
/**
 * @brief Group mutually exclusive tool buttons.
 *
 * @details The pair behaves as one visual group while retaining two distinct actions.
 *
 * @param aParent Owning Qt widget.
 * @param aFirst First button in the group.
 * @param aSecond Second button in the group.
 *
 * @return None.
 */
//------------------------------------------------------------------------------
void pairButtons(QWidget *aParent, QPushButton *aFirst, QPushButton *aSecond)
{
   QButtonGroup *tGroup = new QButtonGroup(aParent);
   aFirst->setCheckable(true);
   aSecond->setCheckable(true);
   tGroup->addButton(aFirst);
   tGroup->addButton(aSecond);
   aFirst->setChecked(true);
}

//------------------------------------------------------------------------------
/**
 * @brief Supply the shared Qt style sheet for the application.
 *
 * @details Keep the application palette and state-specific selectors in one stylesheet.
 *
 * @param None.
 *
 * @return Application style sheet.
 */
//------------------------------------------------------------------------------
QString theme()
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
    #mapping, #rack, #footer { border:none; border-top:1px solid #515358; }
    #title { font-size:21px; font-weight:bold; }
    #profile { background:#292a2d; border:1px solid #66686d; padding:4px 8px; font-size:16px; }
    #profile:hover, #profile:focus { border-color:#ff7818; }
    #prompt { font-size:15px; color:#ededee; }
    #columns { background:#303134; border-radius:6px; }
    #columns QLabel, #count { font-size:16px; font-weight:bold; }
    #card { border:2px solid transparent; border-bottom:1px solid #515256; }
    #card:hover { background:#222327; }
    #card QPushButton, #rack #pencil { padding:1px; font-size:15px; }
    #card QComboBox { background:transparent; border:none; padding:2px 5px; font-size:15px; }
    #card QComboBox::drop-down { border:none; width:30px; }
    #card QComboBox::down-arrow { image:none; }
    #card QComboBox:hover, #card QComboBox:focus { border-color:#ff7818; }
    #controls QPushButton { padding:6px 8px; font-size:14px; }
    #controls { border-top:1px solid #525356; }
    QScrollBar:vertical { background:#18191a; width:10px; }
    QScrollBar::handle:vertical { background:#69696c; border-radius:5px; min-height:30px; }
    QScrollBar::add-line:vertical,QScrollBar::sub-line:vertical { height:0; }
    QSplitter::handle { background:#393a3e; }
    QSplitter::handle:hover { background:#ff6700; }
    QScrollBar:horizontal { background:#18191a; height:10px; }
    QScrollBar::handle:horizontal { background:#69696c; border-radius:5px; min-width:30px; }
    QScrollBar::add-line:horizontal,QScrollBar::sub-line:horizontal { width:0; }
    #steps { background:#101114; border-top:1px solid #494a4d; border-bottom:1px solid #494a4d; }
    #steps QPushButton {font-size:18px; border:none; border-radius:0; border-bottom:4px solid transparent; padding:0 18px;}
    #steps QPushButton:checked {background:transparent; color:#ff8a33; border-bottom:4px solid #ff7100;}
    #steps QPushButton:hover {background:#242529;}
    #controls QPushButton {border:1px solid #58595c; padding:8px 14px;}
    #controls QPushButton:checked, #save:enabled, #next {background:#ed6100; color:white; border:1px solid #ff751d;}
    #save, #next {font-size:17px; padding:10px 20px;}
    #next:hover, #save:hover:enabled {background:#ff791f;}
    #about {border:2px solid #e6e6e7; border-radius:14px; padding:0; font-size:17px;}
    #more::menu-indicator {image:none; width:0;}
    #mix {color:#ff811f; font-size:16px; padding:2px 5px;}
    #mix:disabled {color:#727378;}
    #mapping QComboBox {padding:3px; background:#25262a; border:1px solid #646569; min-height:28px;}
    #card QComboBox {padding:0 4px; background:transparent; border:1px solid transparent;}
    #card QComboBox:hover, #card QComboBox:focus {border:1px solid #fc7523;}
    QMenu {background:#202125; color:white; border:1px solid #65666a;}
    QMenu::item {padding:8px 24px;} QMenu::item:selected {background:#b94d06;}
    QMenu::item:disabled {color:#929399;} QMenu::separator {height:1px; background:#525356;}
    QTableWidget {background:#191a1e; alternate-background-color:#222327; color:white; border:1px solid #38393b; font-size:15px;}
    QHeaderView::section {background:#323338; color:#eeeeef; border:none; padding:8px; font-weight:bold;}
  )");
}
} // namespace Studio
} // namespace ColorMapper

// UNCLASSIFIED
