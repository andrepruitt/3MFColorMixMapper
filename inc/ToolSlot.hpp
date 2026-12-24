// UNCLASSIFIED
// Copyright (c) 2026 Salt City Software
/** @file ToolSlot.hpp */

#ifndef COLORMAPPER_TOOLSLOT_HPP
#define COLORMAPPER_TOOLSLOT_HPP

#include <QLabel>
#include <QComboBox>
#include <QPushButton>

namespace ColorMapper
{
struct ToolSlot
{
   //------------------------------------------------------------------------------
   /**
    * @brief Initialize ToolSlot for one filament position.
    *
    * @param aNumber One-based tool number.
    * @param aCode Prusa whole-triangle paint code for this tool.
    * @param aColor Filament RGB value.
    */
   //------------------------------------------------------------------------------
   ToolSlot(int aNumber, QString aCode, QColor aColor);
   int mNumber;   // 1-based source ID or INDX slot
   QString mCode; // PrusaSlicer mmu_segmentation whole-triangle code
   QColor mColor;
   QPushButton *mSlotLabel = nullptr;
   QPushButton *mColorBtn = nullptr;
   QLabel *mArrowLabel = nullptr;
   QComboBox *mTargetCombo = nullptr;
};
} // namespace ColorMapper

#endif // COLORMAPPER_TOOLSLOT_HPP

// UNCLASSIFIED
