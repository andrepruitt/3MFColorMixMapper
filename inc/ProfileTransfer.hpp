// UNCLASSIFIED
// Copyright (c) 2026 Salt City Software
//------------------------------------------------------------------------------
/**
 * @file ProfileTransfer.hpp
 * @brief Declare the interface to exchange printer profiles as versioned JSON.
 * @date 2026-12-25
 *
 * @details Validate the incoming collection before merging. A local name collision can denote either
 *    the same profile or a different printer.
 *
 * @param None. Inputs are documented on the individual functions.
 *
 * @return No file-level return value.
 */
//------------------------------------------------------------------------------

#ifndef COLORMAPPER_PROFILETRANSFER_HPP
#define COLORMAPPER_PROFILETRANSFER_HPP

#include "PrinterProfiles.hpp"
#include <QJsonArray>
#include <QJsonDocument>
#include <QSaveFile>

namespace ColorMapper
{
/** Portable profile data only. Printer commands always come from the local catalog. */
namespace ProfileTransfer
{
const int MaxBytes = 8 * 1024 * 1024;

//------------------------------------------------------------------------------
/**
 * @brief Proposed merge together with the names and conflicts shown for confirmation.
 *
 * @details Validate the incoming collection before merging. A local name collision can denote either
 *    the same profile or a different printer.
 *
 * @param None.
 *
 * @return Not applicable to a type declaration.
 */
//------------------------------------------------------------------------------
struct Import
{
   PrinterProfiles mProfiles;
   QStringList mAdded;
   int mSkipped = 0;
   int mRenamed = 0;
   int mPreferred = -1;
};

//------------------------------------------------------------------------------
/**
 * @brief Reject invalid profile data with the supplied message.
 *
 * @details A failed condition interrupts staging before the active collection is modified.
 *
 * @param aValid Validation result.
 * @param aMessage Explanation for invalid input.
 *
 * @return None.
 * @throws std::runtime_error The supplied condition is false.
 */
//------------------------------------------------------------------------------
void require(bool aValid, const QString &aMessage);

//------------------------------------------------------------------------------
/**
 * @brief Write selected profiles to a portable JSON file.
 *
 * @details A single-profile export uses an index relative to its own one-entry list.
 *
 * @param aPath File path.
 * @param aSource Profiles to export.
 * @param aAll Whether to include inactive profiles.
 *
 * @return None.
 * @throws std::runtime_error The requested export cannot be written.
 */
//------------------------------------------------------------------------------
void write(const QString &aPath, const PrinterProfiles &aSource, bool aAll);

//------------------------------------------------------------------------------
/**
 * @brief Validate one profile before merging it into the destination collection.
 *
 * @details Check the optional tower mode and filament fields separately so older exports remain
 *    readable.
 *
 * @param aItem Profile JSON record.
 * @param aNumber Record number for error reporting.
 *
 * @return Validated printer profile from one JSON record.
 * @throws std::runtime_error The record does not satisfy the profile schema.
 */
//------------------------------------------------------------------------------
PrinterProfile decode(const QJsonObject &aItem, int aNumber);

//------------------------------------------------------------------------------
/**
 * @brief Resolve collisions deterministically, including a repeat import of renamed copies.
 *
 * @details Keep the receiving printer when an imported name refers to a different configuration.
 *
 * @param aDraft Staged changes.
 * @param aEntry Incoming printer profile.
 * @param aNames Lookup of assigned profile names.
 *
 * @return Index of the retained or imported profile.
 */
//------------------------------------------------------------------------------
int merge(Import &aDraft, const PrinterProfile &aEntry, QMap<QString, int> &aNames);

//------------------------------------------------------------------------------
/**
 * @brief Stage a complete profile import without modifying the local collection.
 *
 * @details Complete validation before publishing the proposed merge to the caller.
 *
 * @param aPath File path.
 * @param aLocal Profiles already on this computer.
 *
 * @return Staged profile import including conflict resolution.
 * @throws std::runtime_error The file is unreadable or contains invalid profile data.
 */
//------------------------------------------------------------------------------
Import read(const QString &aPath, const PrinterProfiles &aLocal);
} // namespace ProfileTransfer
} // namespace ColorMapper

#endif // COLORMAPPER_PROFILETRANSFER_HPP

// UNCLASSIFIED
