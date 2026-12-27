// UNCLASSIFIED
// Copyright (c) 2026 Salt City Software
//------------------------------------------------------------------------------
/**
 * @file ModeChoices.cpp
 * @brief Illustrate mapping choices in the preview and tool panels.
 * @date 2026-12-27
 *
 * @details The closed control keeps the short title. Its popup shows a larger
 *    example and describes the effect on the model or printer assignments.
 *
 * @param None.
 * @return No file-level return value.
 */
//------------------------------------------------------------------------------
#include "Studio.hpp"
#include <QListView>
#include <QStyledItemDelegate>

namespace ColorMapper
{
namespace Studio
{
namespace
{
//------------------------------------------------------------------------------
/**
 * @brief Draw one illustrated choice and its explanation.
 * @details Explicit foreground and background colors keep the list readable
 *    under both light and dark desktop themes.
 * @param None.
 * @return Not applicable to a type declaration.
 */
//------------------------------------------------------------------------------
class ChoiceRows final : public QStyledItemDelegate
{
public:
   using QStyledItemDelegate::QStyledItemDelegate;

   //------------------------------------------------------------------------------
   /**
    * @brief Reserve room for a title and a second line of guidance.
    * @details The popup can extend past the closed control in a narrow panel.
    * @param None. The row dimensions are shared by all choices.
    * @return Preferred row dimensions in logical pixels.
    */
   //------------------------------------------------------------------------------
   QSize sizeHint(const QStyleOptionViewItem &, const QModelIndex &) const override
   {
      return QSize(390, 62);
   }

   //------------------------------------------------------------------------------
   /**
    * @brief Render a color sample and two lines of text.
    * @details Highlight the keyboard or mouse selection with an orange edge.
    * @param aPainter Painter borrowed from the list.
    * @param aOption Available rectangle and current selection state.
    * @param aIndex Row containing the icon, title and description.
    * @return None.
    */
   //------------------------------------------------------------------------------
   void paint(QPainter *aPainter, const QStyleOptionViewItem &aOption, const QModelIndex &aIndex) const override
   {
      const QRect tRow = aOption.rect;
      const bool tActive = aOption.state & QStyle::State_Selected;
      aPainter->save();
      aPainter->fillRect(tRow, QColor(tActive ? "#493123" : "#202329"));
      if (tActive)
      {
         aPainter->fillRect(tRow.left(), tRow.top(), 4, tRow.height(), QColor("#ff812c"));
      }
      const QIcon tIcon = qvariant_cast<QIcon>(aIndex.data(Qt::DecorationRole));
      tIcon.paint(aPainter, tRow.left() + 12, tRow.center().y() - 17, 48, 34);
      QFont tFont = aOption.font;
      for (int tLine = 0; tLine < 2; ++tLine)
      {
         tFont.setBold(tLine == 0);
         tFont.setPixelSize(tLine == 0 ? 15 : 13);
         aPainter->setFont(tFont);
         aPainter->setPen(QColor(tLine == 0 ? "#ffffff" : "#d1d8e2"));
         const QString tText = aIndex.data(tLine == 0 ? Qt::DisplayRole : Qt::AccessibleDescriptionRole).toString();
         const QRect tArea(tRow.left() + 70, tRow.top() + 8 + 22 * tLine, tRow.width() - 78, 22);
         aPainter->drawText(tArea, Qt::AlignLeft | Qt::AlignVCenter,
                            aPainter->fontMetrics().elidedText(tText, Qt::ElideRight, tArea.width()));
      }
      aPainter->restore();
   }
};

//------------------------------------------------------------------------------
/**
 * @brief Draw example swatches for a preview or matching policy.
 * @details Physical colors use solid blocks. Thin stripes represent alternating
 *    spools and the realistic example retains subtle surface texture.
 * @param aPreview True for the preview control.
 * @param aRow Option index in the corresponding list.
 * @return A high-resolution sample for both the popup and closed control.
 */
//------------------------------------------------------------------------------
QIcon sampleIcon(bool aPreview, int aRow)
{
   QPixmap tImage(96, 68);
   tImage.fill(Qt::transparent);
   QPainter tPainter(&tImage);
   tPainter.setRenderHint(QPainter::Antialiasing);
   tPainter.setPen(Qt::NoPen);
   const int tCount = aPreview ? 1 : 3;
   const int tWidth = aPreview ? 88 : 26;
   const QColor tSolid[] = {QColor("#ff6948"), QColor("#ffb045"), QColor("#50cbed")};
   for (int tI = 0; tI < tCount; ++tI)
   {
      const QRect tBox(4 + 31 * tI, 5, tWidth, 58);
      QPainterPath tClip;
      tClip.addRoundedRect(tBox, 7, 7);
      tPainter.setClipPath(tClip);
      const bool tStripes = aPreview ? aRow != 0 : aRow == 2 || (aRow != 0 && tI == 1);
      tPainter.fillRect(tBox, tSolid[aPreview ? 1 : tI]);
      if (tStripes)
      {
         const bool tSoft = aPreview ? aRow == 2 : aRow == 3;
         const int tPitch = aPreview && tSoft ? 7 : 14;
         const QColor tAccent = tSoft ? QColor("#df8737") : tSolid[aPreview ? 2 : (tI + 1) % 3];
         for (int tY = 9; tY < tBox.bottom(); tY += tPitch)
         {
            tPainter.fillRect(tBox.left(), tY, tWidth, tPitch / 2, tAccent);
         }
      }
      QLinearGradient tLight(tBox.topLeft(), tBox.topRight());
      tLight.setColorAt(0, QColor(255, 255, 255, 65));
      tLight.setColorAt(1, QColor(0, 0, 0, 48));
      tPainter.fillRect(tBox, tLight);
   }
   tPainter.end();
   tImage.setDevicePixelRatio(2);
   return QIcon(tImage);
}
} // namespace

//------------------------------------------------------------------------------
/**
 * @brief Install the illustrated preview or Auto-match menu.
 * @details Retain the original item order and user data used by undo and redo.
 * @param aBox Populated mode selector.
 * @param aPreview True for the mapped preview.
 * @return None.
 */
//------------------------------------------------------------------------------
void illustrateChoices(QComboBox *aBox, bool aPreview)
{
   const QStringList tPreview{"Show the average color of each blend.",
                              "See which spool prints each layer.",
                              "Simulate fine ridges and light transmission."};
   const QStringList tMatch{"Use only the spools loaded in the printer.",
                            "Blend only when it improves the match.",
                            "Mix even when a loaded spool matches.",
                            "Favor solids and low-contrast pairs."};
   const QStringList &tDescriptions = aPreview ? tPreview : tMatch;
   aBox->setIconSize(QSize(36, 26));
   aBox->setMinimumHeight(44);
   aBox->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
   aBox->setMinimumContentsLength(8);
   aBox->setStyleSheet("QComboBox {combobox-popup: 0; font-size:15px; color:#f6f8ff;}"
                       "QComboBox:disabled {color:#b7bfca;}");
   QListView *tView = new QListView(aBox);
   tView->setMinimumWidth(394);
   tView->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
   aBox->setView(tView);
   aBox->setItemDelegate(new ChoiceRows(tView));
   for (int tI = 0; tI < aBox->count(); ++tI)
   {
      aBox->setItemIcon(tI, sampleIcon(aPreview, tI));
      aBox->setItemData(tI, tDescriptions.value(tI), Qt::AccessibleDescriptionRole);
      aBox->setItemData(tI, tDescriptions.value(tI), Qt::ToolTipRole);
   }
}
} // namespace Studio
} // namespace ColorMapper
// UNCLASSIFIED
