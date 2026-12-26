// UNCLASSIFIED
// Copyright (c) 2026 Salt City Software
//------------------------------------------------------------------------------
/**
 * @file PlatePicker.hpp
 * @brief Declare the interface to select one build plate using preview thumbnails.
 * @date 2026-12-25
 *
 * @details Embedded images can be shown immediately. Background rendering fills missing previews
 *    without changing the selected plate.
 *
 * @param None. Inputs are documented on the individual functions.
 *
 * @return No file-level return value.
 */
//------------------------------------------------------------------------------

#ifndef COLORMAPPER_PLATEPICKER_HPP
#define COLORMAPPER_PLATEPICKER_HPP

#include <QWidget>

namespace ColorMapper
{
struct Project;

//------------------------------------------------------------------------------
/**
 * @brief Show the occupied plates.
 *
 * @details Return the actual plate ID, or zero on cancel. Only an accepted dialog should trigger
 *    conversion of an individual plate.
 *
 * @param aParent Owning Qt widget.
 * @param aProject Project being processed.
 *
 * @return Selected plate ID, or zero on cancel.
 */
//------------------------------------------------------------------------------
int choosePlate(QWidget *aParent, const Project &aProject);
} // namespace ColorMapper

#endif // COLORMAPPER_PLATEPICKER_HPP

// UNCLASSIFIED
