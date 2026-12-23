// UNCLASSIFIED
// Copyright (c) 2026 Salt City Software
/** @file Validation.cpp */

#include "Validation.hpp"
#include <stdexcept>

namespace ColorMapper
{
namespace Validation
{
/** Avoid constructing a QString for every successful XML validation. */
void require(bool aOk, const char *aMessage)
{
   if (!aOk)
   {
      throw std::runtime_error(aMessage);
   }
}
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
