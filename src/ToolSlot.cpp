// UNCLASSIFIED
// Copyright (c) 2026 Salt City Software
//------------------------------------------------------------------------------
/**
 * @file ToolSlot.cpp
 * @brief Associate a numbered filament with its controls.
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

#include "ToolSlot.hpp"

namespace ColorMapper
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
ToolSlot::ToolSlot(int aNumber, QString aCode, QColor aColor) : mNumber(aNumber), mCode(aCode), mColor(aColor)
{
}
} // namespace ColorMapper

// UNCLASSIFIED
