// UNCLASSIFIED
// Copyright (c) 2026 Salt City Software
//------------------------------------------------------------------------------
/**
 * @file Validation.cpp
 * @brief Report failed project invariants consistently.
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

#include "Validation.hpp"
#include <stdexcept>

namespace ColorMapper
{
namespace Validation
{
//------------------------------------------------------------------------------
/**
 * @brief Avoid constructing a QString for every successful XML validation.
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
void require(bool aOk, const char *aMessage)
{
   if (!aOk)
   {
      throw std::runtime_error(aMessage);
   }
}

//------------------------------------------------------------------------------
/**
 * @brief Reject invalid input before publishing a partial project.
 *
 * @details Preserve the contextual details supplied by the caller when reporting the failure.
 *
 * @param aOk Condition required by the caller.
 * @param aMessage Diagnostic supplied on failure.
 *
 * @return None.
 * @throws std::runtime_error If the condition is false.
 */
//------------------------------------------------------------------------------
void require(bool aOk, const QString &aMessage)
{
   if (!aOk)
   {
      throw std::runtime_error(aMessage.toStdString());
   }
}

} // namespace Validation
} // namespace ColorMapper

// UNCLASSIFIED
