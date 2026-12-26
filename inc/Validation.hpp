// UNCLASSIFIED
// Copyright (c) 2026 Salt City Software
//------------------------------------------------------------------------------
/**
 * @file Validation.hpp
 * @brief Declare the interface to report failed project invariants consistently.
 * @date 2026-12-25
 *
 * @details Callers pass the diagnostic appropriate to the current operation so a failed check can be
 *    reported at the file-operation boundary.
 *
 * @param None. Inputs are documented on the individual functions.
 *
 * @return No file-level return value.
 */
//------------------------------------------------------------------------------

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
 * @details Construct a diagnostic only if the condition fails.
 *
 * @param aOk Condition required by the caller.
 * @param aMessage Diagnostic supplied on failure.
 *
 * @return None.
 * @throws std::runtime_error If the condition is false.
 */
//------------------------------------------------------------------------------
void require(bool aOk, const char *aMessage);

//------------------------------------------------------------------------------
/**
 * @brief Reject invalid input with a diagnostic containing project details.
 *
 * @details Construct a diagnostic only if the condition fails.
 *
 * @param aOk Condition required by the caller.
 * @param aMessage Diagnostic supplied on failure.
 *
 * @return None.
 * @throws std::runtime_error If the condition is false.
 */
//------------------------------------------------------------------------------
void require(bool aOk, const QString &aMessage);
} // namespace Validation
} // namespace ColorMapper

#endif // COLORMAPPER_VALIDATION_HPP

// UNCLASSIFIED
