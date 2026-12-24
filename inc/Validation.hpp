// UNCLASSIFIED
// Copyright (c) 2026 Salt City Software
/** @file Validation.hpp */

#ifndef COLORMAPPER_VALIDATION_HPP
#define COLORMAPPER_VALIDATION_HPP

#include <QString>

namespace ColorMapper
{
namespace Validation
{
//------------------------------------------------------------------------------
/**
 * @brief Reject invalid input before publishing a partial project.
 *
 * @param aOk Condition required by the caller.
 * @param aMessage Diagnostic supplied on failure.
 * @throws std::runtime_error If the condition is false.
 */
//------------------------------------------------------------------------------
void require(bool aOk, const char *aMessage);

//------------------------------------------------------------------------------
/**
 * @brief Reject invalid input with a diagnostic containing project details.
 *
 * @param aOk Condition required by the caller.
 * @param aMessage Diagnostic supplied on failure.
 * @throws std::runtime_error If the condition is false.
 */
//------------------------------------------------------------------------------
void require(bool aOk, const QString &aMessage);
} // namespace Validation
} // namespace ColorMapper

#endif // COLORMAPPER_VALIDATION_HPP

// UNCLASSIFIED
