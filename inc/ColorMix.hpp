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
/**
 * @param aMix Blend recipe.
 * @return True for a recipe with position-dependent mixing.
 */
bool gradient(const QJsonObject &aMix);

/**
 * @param aMixes Ordered virtual tool recipes.
 * @param aSource Source tool ID.
 * @return Zero-based recipe index, or -1 when the source is absent.
 */
int indexOf(const QJsonArray &aMixes, int aSource);

/**
 * Validate both editor output and untrusted archive recipes before use.
 * @param aMixes Ordered virtual tool recipes.
 * @param aCount Physical slot count.
 * @return True when the supplied color data meets the editor constraints.
 */
bool valid(const QJsonArray &aMixes, int aCount);

/**
 * Predict the displayed color with the same model used to search recipes.
 * @param aMix Blend recipe.
 * @param aRack Physical slot colors.
 * @return Predicted blend color.
 */
QColor preview(const QJsonObject &aMix, const Palette &aRack, const OpticalWeights &aWeights = OpticalWeights());

enum class Mode
{
   Physical,
   Needed,
   All
};

/** Build a complete plan before changing the preview or undo stack. */
struct Plan
{
   Mapping mMap;
   QJsonArray mMixes;
   PartEdits mEdits;
};
/**
 * @param aProject Project being processed.
 * @param aSource Editable source colors.
 * @param aRack Physical slot colors.
 * @param aCurrent Existing recipes.
 * @param aEdits Per-leaf overrides.
 * @param aMode Virtual color policy.
 * @return Assignment plan including virtual recipes and local overrides.
 */
Plan match(const Project &aProject, const Palette &aSource, const Palette &aRack, const QJsonArray &aCurrent,
           const PartEdits &aEdits, Mode aMode, const OpticalWeights &aWeights = OpticalWeights());

/**
 * Fit imported blends to physical spools, retaining their source IDs and order.
 * @param aProject Project being processed.
 * @param aSource Editable source colors.
 * @param aRack Physical slot colors.
 * @param aCurrent Existing recipes.
 * @return Recipes expressed in loaded printer colors.
 */
QJsonArray fit(const Project &aProject, const Palette &aSource, const Palette &aRack, const QJsonArray &aCurrent,
               const OpticalWeights &aWeights = OpticalWeights());

/**
 * @param aRack Physical slot colors.
 * @param aMixes Ordered virtual tool recipes.
 * @return Physical rack followed by computed virtual colors.
 */
Palette destinations(Palette aRack, const QJsonArray &aMixes, const OpticalWeights &aWeights = OpticalWeights());

/**
 * Build PrusaSlicer FullSpectrum v1 metadata with absolute one-based IDs.
 * @param aRack Physical slot colors.
 * @param aMixes Ordered virtual tool recipes.
 * @return Encoded Prusa ColorMix metadata.
 */
QJsonObject encode(const Palette &aRack, const QJsonArray &aMixes, const OpticalWeights &aWeights = OpticalWeights());

/**
 * Read Prusa virtual extruders into the project.
 * @param aProject Project being processed.
 * @param aBytes Serialized ColorMix configuration.
 */
void decode(Project &aProject, const QByteArray &aBytes);
} // namespace ColorMix
} // namespace ColorMapper

#endif // COLORMAPPER_COLORMIX_HPP

// UNCLASSIFIED
