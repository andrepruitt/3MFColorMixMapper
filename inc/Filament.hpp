// UNCLASSIFIED
// Copyright (c) 2026 Salt City Software
//------------------------------------------------------------------------------
/**
 * @file Filament.hpp
 * @brief Declare the interface to read and validate filament properties and catalogs.
 * @date 2026-12-25
 *
 * @details Profiles keep their own spool details. A catalog update supplies choices without requiring
 *    a printer to remain linked to the catalog.
 *
 * @param None. Inputs are documented on the individual functions.
 *
 * @return No file-level return value.
 */
//------------------------------------------------------------------------------
#ifndef COLORMAPPER_FILAMENT_HPP
#define COLORMAPPER_FILAMENT_HPP
#include <QJsonObject>
#include <QDateTime>
#include <QVector>
namespace ColorMapper
{
namespace Filament
{
enum
{
   MaxBytes = 16 * 1024 * 1024,
   MaxText = 160
};

//------------------------------------------------------------------------------
/**
 * @brief Validate optional spool metadata, including slots hidden by the current tool count.
 *
 * @details Optional material data is indexed by physical slot, including temporarily hidden slots.
 *
 * @param aSlots Filament records keyed by one-based slot number.
 *
 * @return True when every supplied record has a valid slot and supported fields.
 */
//------------------------------------------------------------------------------
bool valid(const QJsonObject &aSlots);

//------------------------------------------------------------------------------
/**
 * @brief Validated local snapshot of one upstream catalog.
 *
 * @details Profiles keep their own spool details. A catalog update supplies choices without requiring
 *    a printer to remain linked to the catalog.
 *
 * @param None.
 *
 * @return Not applicable to a type declaration.
 */
//------------------------------------------------------------------------------
struct Catalog
{
   QDateTime mDate;
   QVector<QJsonObject> mRows;

   //------------------------------------------------------------------------------
   /**
    * @brief Validate the source, schema, timestamp and filament records before changing the local
    *    cache.
    *
    * @details Validate the catalog envelope before indexing individual records and checking their
    *    identifiers.
    *
    * @param aData Complete JSON snapshot in UTF-8.
    * @param aSource Expected identifier of the upstream catalog.
    *
    * @return Validated snapshot with its upstream revision date.
    * @throws std::runtime_error The snapshot does not pass catalog validation.
    */
   //------------------------------------------------------------------------------
   static Catalog parse(const QByteArray &aData, const QString &aSource);

   //------------------------------------------------------------------------------
   /**
    * @brief Replace a missing, damaged or older catalog only after validating the complete candidate.
    *
    * @details Check the candidate before replacing the local file so an interrupted write cannot
    *    remove the working copy.
    *
    * @param aPath Local catalog filename.
    * @param aSource Expected identifier of the upstream catalog.
    * @param aData Complete JSON snapshot in UTF-8.
    *
    * @return True after replacement, false if the cached version is already as recent.
    * @throws std::runtime_error The candidate is invalid or the atomic write fails.
    */
   //------------------------------------------------------------------------------
   static bool install(const QString &aPath, const QString &aSource, const QByteArray &aData);

   //------------------------------------------------------------------------------
   /**
    * @brief Read a local catalog subject to the configured byte limit.
    *
    * @details The same parser checks installed data and candidate updates.
    *
    * @param aPath Local catalog filename.
    *
    * @return Raw bytes to pass to parse().
    * @throws std::runtime_error The file cannot be opened or exceeds the size limit.
    */
   //------------------------------------------------------------------------------
   static QByteArray read(const QString &aPath);
};
} // namespace Filament
} // namespace ColorMapper
#endif
// UNCLASSIFIED
