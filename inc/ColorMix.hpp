// UNCLASSIFIED
// Copyright (c) 2026 Salt City Software
/** @file ColorMix.hpp */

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
 * @param aMix Blend recipe.
 * @return True for a recipe with position-dependent mixing.
 */
//------------------------------------------------------------------------------
bool gradient(const QJsonObject &aMix);

//------------------------------------------------------------------------------
/**
 * @brief Locate an imported recipe using its source ID, even if its rack position changed.
 *
 * @param aMixes Ordered virtual tool recipes.
 * @param aSource Source tool ID.
 * @return Zero-based recipe index, or -1 when the source is absent.
 */
//------------------------------------------------------------------------------
int indexOf(const QJsonArray &aMixes, int aSource);

//------------------------------------------------------------------------------
/**
 * @brief Check recipe types, tool references, component weights and gradient bounds.
 *
 * @param aMixes Ordered virtual tool recipes.
 * @param aCount Number of physical tools before the virtual slots.
 * @return True when all recipes fit the physical rack and destination limit.
 */
//------------------------------------------------------------------------------
bool valid(const QJsonArray &aMixes, int aCount);

//------------------------------------------------------------------------------
/**
 * @brief Predict the display color using the same optical weights as the recipe search.
 *
 * @param aMix Blend recipe.
 * @param aRack Physical slot colors.
 * @param aWeights Relative visibility by physical slot. Missing entries have unit weight.
 * @return Predicted RGB color, or an invalid color if the recipe cannot be evaluated.
 */
//------------------------------------------------------------------------------
QColor preview(const QJsonObject &aMix, const Palette &aRack, const OpticalWeights &aWeights = OpticalWeights());

enum class Mode
{
   Physical, // Assign only loaded spools.
   Needed,   // Consider blends when the best spool is outside the color tolerance.
   All       // Require a virtual destination even for an exact physical match.
};

/** Build a complete plan before changing the preview or undo stack. */
struct Plan
{
   Mapping mMap;
   QJsonArray mMixes;
   PartEdits mEdits;
};

//------------------------------------------------------------------------------
/**
 * @brief Plan virtual and physical assignments together. Imported recipes are considered first so their
 *    relative order survives remapping.
 *
 * @param aProject Project being processed.
 * @param aSource Editable source colors.
 * @param aRack Physical slot colors.
 * @param aCurrent Existing recipes.
 * @param aEdits Per-leaf overrides.
 * @param aMode Virtual color policy.
 * @param aWeights Relative visibility by physical slot. Missing entries have unit weight.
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
 * @param aProject Project being processed.
 * @param aSource Editable source colors.
 * @param aRack Physical slot colors.
 * @param aCurrent Existing recipes.
 * @param aWeights Relative visibility by physical slot. Missing entries have unit weight.
 * @return Recipes expressed in loaded printer colors.
 */
//------------------------------------------------------------------------------
QJsonArray fit(const Project &aProject, const Palette &aSource, const Palette &aRack, const QJsonArray &aCurrent,
               const OpticalWeights &aWeights = OpticalWeights());

//------------------------------------------------------------------------------
/**
 * @brief Append virtual swatches after the physical slots in recipe order.
 *
 * @param aRack Physical slot colors.
 * @param aMixes Ordered virtual tool recipes.
 * @param aWeights Relative visibility by physical slot. Missing entries have unit weight.
 * @return Physical rack followed by computed virtual colors.
 */
//------------------------------------------------------------------------------
Palette destinations(Palette aRack, const QJsonArray &aMixes, const OpticalWeights &aWeights = OpticalWeights());

//------------------------------------------------------------------------------
/**
 * @brief Build PrusaSlicer FullSpectrum v1 metadata with absolute one-based IDs.
 *
 * @param aRack Physical slot colors.
 * @param aMixes Ordered virtual tool recipes.
 * @param aWeights Relative visibility by physical slot. Missing entries have unit weight.
 * @return Encoded Prusa ColorMix metadata.
 */
//------------------------------------------------------------------------------
QJsonObject encode(const Palette &aRack, const QJsonArray &aMixes, const OpticalWeights &aWeights = OpticalWeights());

//------------------------------------------------------------------------------
/**
 * @brief Read Prusa virtual extruders into the project.
 *
 * @param aProject Project being processed.
 * @param aBytes Serialized ColorMix configuration.
 * @throws std::runtime_error The metadata contains malformed recipes or inconsistent tool IDs.
 */
//------------------------------------------------------------------------------
void decode(Project &aProject, const QByteArray &aBytes);
} // namespace ColorMix
} // namespace ColorMapper

#endif // COLORMAPPER_COLORMIX_HPP

// UNCLASSIFIED
