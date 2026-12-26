// UNCLASSIFIED
// Copyright (c) 2026 Salt City Software
//------------------------------------------------------------------------------
/**
 * @file ToolSlot.hpp
 * @brief Declare the interface to associate a numbered filament with its controls.
 * @date 2026-12-25
 *
 * @details The row carries both the tool identity and the widgets used to display it. Do not infer a
 *    tool number from a layout position.
 *
 * @param None. Inputs are documented on the individual functions.
 *
 * @return No file-level return value.
 */
//------------------------------------------------------------------------------

#ifndef COLORMAPPER_TOOLSLOT_HPP
#define COLORMAPPER_TOOLSLOT_HPP

#include <QLabel>
#include <QComboBox>
#include <QPushButton>

namespace ColorMapper
{
//------------------------------------------------------------------------------
/**
 * @brief Associate a numbered filament with its controls.
 *
 * @details The row carries both the tool identity and the widgets used to display it. Do not infer a
 *    tool number from a layout position.
 *
 * @param None.
 *
 * @return Not applicable to a type declaration.
 */
//------------------------------------------------------------------------------
struct ToolSlot
{
   //------------------------------------------------------------------------------
   /**
    * @brief Initialize ToolSlot for one filament position.
    *
    * @details The stable number links palette entries to their controls even when the visible list is
    *    rebuilt.
    *
    * @param aNumber One-based tool number.
    * @param aCode Prusa whole-triangle paint code for this tool.
    * @param aColor Filament RGB value.
    *
    * @return No value is returned by a constructor.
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
