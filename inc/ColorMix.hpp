// UNCLASSIFIED
// Copyright (c) 2026 Salt City Software
//------------------------------------------------------------------------------
/**
 * @file ColorMix.hpp
 * @brief Declare the interface to choose physical spools and mixed colors for a source palette.
 * @date 2026-12-25
 *
 * @details Virtual IDs follow the physical rack. Keep optical weights out of the saved material ratios
 *    so that a later load applies them only once.
 *
 * @param None. Inputs are documented on the individual functions.
 *
 * @return No file-level return value.
 */
//------------------------------------------------------------------------------

#ifndef COLORMAPPER_COLORMIX_HPP
#define COLORMAPPER_COLORMIX_HPP

#include "Project.hpp"
#include <QJsonDocument>
#include <QJsonObject>
#include <stdexcept>

namespace ColorMapper
{
/** Recipes retain source IDs on import. Destination IDs follow the physical rack. */
namespace ColorMix
{
//------------------------------------------------------------------------------
/**
 * @brief Distinguish a height-dependent gradient from a fixed-ratio blend.
 *
 * @details The recipe kind selects the interpretation of the component fields.
 *
 * @param aMix Blend recipe.
 *
 * @return True for a recipe with position-dependent mixing.
 */
//------------------------------------------------------------------------------
bool gradient(const QJsonObject &aMix);

//------------------------------------------------------------------------------
/**
 * @brief Locate an imported recipe using its source ID, even if its rack position changed.
 *
 * @details Imported identifiers may have gaps, so an ID is not necessarily its array position.
 *
 * @param aMixes Ordered virtual tool recipes.
 * @param aSource Source tool ID.
 *
 * @return Zero-based recipe index, or -1 when the source is absent.
 */
//------------------------------------------------------------------------------
int indexOf(const QJsonArray &aMixes, int aSource);

//------------------------------------------------------------------------------
/**
 * @brief Check recipe types, tool references, component weights and gradient bounds.
 *
 * @details Validate the whole list against the available tool address space before exposing it to the
 *    editor.
 *
 * @param aMixes Ordered virtual tool recipes.
 * @param aCount Number of physical tools before the virtual slots.
 *
 * @return True when all recipes fit the physical rack and destination limit.
 */
//------------------------------------------------------------------------------
bool valid(const QJsonArray &aMixes, int aCount);

//------------------------------------------------------------------------------
/**
 * @brief Predict the display color using the same optical weights as the recipe search.
 *
 * @details A gradient varies by height. A fixed blend uses the material visibility estimates supplied
 *    for its physical components.
 *
 * @param aMix Blend recipe.
 * @param aRack Physical slot colors.
 * @param aWeights Relative visibility by physical slot. Missing entries have unit weight.
 *
 * @return Predicted RGB color, or an invalid color if the recipe cannot be evaluated.
 */
//------------------------------------------------------------------------------
QColor preview(const QJsonObject &aMix, const Palette &aRack, const OpticalWeights &aWeights = OpticalWeights());

enum class Mode
{
   Physical, // Assign only loaded spools.
   Needed,   // Consider blends when the best spool is outside the color tolerance.
   All,      // Require a virtual destination even for an exact physical match.
   Smooth    // Favor physical spools and low-contrast pairs to reduce banding.
};

//------------------------------------------------------------------------------
/**
 * @brief Build a complete plan before changing the preview or undo stack.
 *
 * @details Keep pinned recipes and the edits that reference them synchronized when a virtual ID
 *    changes.
 *
 * @param None.
 *
 * @return Not applicable to a type declaration.
 */
//------------------------------------------------------------------------------
struct Plan
{
   Mapping mMap;
   QJsonArray mMixes;
   PartEdits mEdits;
};

//------------------------------------------------------------------------------
/**
 * @brief Plan virtual and physical assignments together.
 *
 * @details Imported recipes are considered first so their relative order survives remapping.
 *    Accumulate all changes in a plan. Callers can then apply the result in one undo step.
 *
 * @param aProject Project being processed.
 * @param aSource Editable source colors.
 * @param aRack Physical slot colors.
 * @param aCurrent Existing recipes.
 * @param aEdits Per-leaf overrides.
 * @param aMode Virtual color policy.
 * @param aWeights Relative visibility by physical slot. Missing entries have unit weight.
 *
 * @return Assignment plan including virtual recipes and local overrides.
 * @throws std::runtime_error A source is unknown or the requested policy cannot produce a valid plan.
 */
//------------------------------------------------------------------------------
Plan match(const Project &aProject, const Palette &aSource, const Palette &aRack, const QJsonArray &aCurrent,
           const PartEdits &aEdits, Mode aMode, const OpticalWeights &aWeights = OpticalWeights());

//------------------------------------------------------------------------------
/**
 * @brief Fit imported blends to physical spools, retaining their source IDs and order.
 *
 * @details Use the target swatch to refit a recipe when its original physical spools are unavailable.
 *
 * @param aProject Project being processed.
 * @param aSource Editable source colors.
 * @param aRack Physical slot colors.
 * @param aCurrent Existing recipes.
 * @param aWeights Relative visibility by physical slot. Missing entries have unit weight.
 *
 * @return Recipes expressed in loaded printer colors.
 */
//------------------------------------------------------------------------------
QJsonArray fit(const Project &aProject, const Palette &aSource, const Palette &aRack, const QJsonArray &aCurrent,
               const OpticalWeights &aWeights = OpticalWeights());

//------------------------------------------------------------------------------
/**
 * @brief Append virtual swatches after the physical slots in recipe order.
 *
 * @details Physical slots occupy the first range of IDs and each following recipe contributes a
 *    swatch.
 *
 * @param aRack Physical slot colors.
 * @param aMixes Ordered virtual tool recipes.
 * @param aWeights Relative visibility by physical slot. Missing entries have unit weight.
 *
 * @return Physical rack followed by computed virtual colors.
 */
//------------------------------------------------------------------------------
Palette destinations(Palette aRack, const QJsonArray &aMixes, const OpticalWeights &aWeights = OpticalWeights());

//------------------------------------------------------------------------------
/**
 * @brief Build PrusaSlicer FullSpectrum v1 metadata with absolute one-based IDs.
 *
 * @details Write the physical rack separately so an imported recipe can be interpreted against its
 *    original materials.
 *
 * @param aRack Physical slot colors.
 * @param aMixes Ordered virtual tool recipes.
 * @param aWeights Relative visibility by physical slot. Missing entries have unit weight.
 *
 * @return Encoded Prusa ColorMix metadata.
 */
//------------------------------------------------------------------------------
QJsonObject encode(const Palette &aRack, const QJsonArray &aMixes, const OpticalWeights &aWeights = OpticalWeights());

//------------------------------------------------------------------------------
/**
 * @brief Read Prusa virtual extruders into the project.
 *
 * @details Check the physical ID set before accepting components that refer to it.
 *
 * @param aProject Project being processed.
 * @param aBytes Serialized ColorMix configuration.
 *
 * @return None.
 * @throws std::runtime_error The metadata contains malformed recipes or inconsistent tool IDs.
 */
//------------------------------------------------------------------------------
void decode(Project &aProject, const QByteArray &aBytes);
} // namespace ColorMix
} // namespace ColorMapper

#endif // COLORMAPPER_COLORMIX_HPP

// UNCLASSIFIED
