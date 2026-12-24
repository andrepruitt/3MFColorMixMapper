// UNCLASSIFIED
// Copyright (c) 2026 Salt City Software
/** @file ProfileTransfer.hpp */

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
 * @param aValid Validation result.
 * @param aMessage Explanation for invalid input.
 * @throws std::runtime_error The supplied condition is false.
 */
//------------------------------------------------------------------------------
void require(bool aValid, const QString &aMessage);

//------------------------------------------------------------------------------
/**
 * @brief Write selected profiles to a portable JSON file.
 *
 * @param aPath File path.
 * @param aSource Profiles to export.
 * @param aAll Whether to include inactive profiles.
 * @throws std::runtime_error The requested export cannot be written.
 */
//------------------------------------------------------------------------------
void write(const QString &aPath, const PrinterProfiles &aSource, bool aAll);

//------------------------------------------------------------------------------
/**
 * @brief Validate one profile before merging it into the destination collection.
 *
 * @param aItem Profile JSON record.
 * @param aNumber Record number for error reporting.
 * @return Validated printer profile from one JSON record.
 * @throws std::runtime_error The record does not satisfy the profile schema.
 */
//------------------------------------------------------------------------------
PrinterProfile decode(const QJsonObject &aItem, int aNumber);

//------------------------------------------------------------------------------
/**
 * @brief Resolve collisions deterministically, including a repeat import of renamed copies.
 *
 * @param aDraft Staged changes.
 * @param aEntry Incoming printer profile.
 * @param aNames Lookup of assigned profile names.
 * @return Index of the retained or imported profile.
 */
//------------------------------------------------------------------------------
int merge(Import &aDraft, const PrinterProfile &aEntry, QMap<QString, int> &aNames);

//------------------------------------------------------------------------------
/**
 * @brief Stage a complete profile import without modifying the local collection.
 *
 * @param aPath File path.
 * @param aLocal Profiles already on this computer.
 * @return Staged profile import including conflict resolution.
 * @throws std::runtime_error The file is unreadable or contains invalid profile data.
 */
//------------------------------------------------------------------------------
Import read(const QString &aPath, const PrinterProfiles &aLocal);
} // namespace ProfileTransfer
} // namespace ColorMapper

#endif // COLORMAPPER_PROFILETRANSFER_HPP

// UNCLASSIFIED
