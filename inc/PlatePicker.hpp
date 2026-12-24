// UNCLASSIFIED
// Copyright (c) 2026 Salt City Software
/** @file PlatePicker.hpp */

#ifndef COLORMAPPER_PLATEPICKER_HPP
#define COLORMAPPER_PLATEPICKER_HPP

#include <QWidget>

namespace ColorMapper
{
struct Project;

//------------------------------------------------------------------------------
/**
 * @brief Show the occupied plates. Return the actual plate ID, or zero on cancel.
 *
 * @param aParent Owning Qt widget.
 * @param aProject Project being processed.
 * @return Selected plate ID, or zero on cancel.
 */
//------------------------------------------------------------------------------
int choosePlate(QWidget *aParent, const Project &aProject);
} // namespace ColorMapper

#endif // COLORMAPPER_PLATEPICKER_HPP

// UNCLASSIFIED
