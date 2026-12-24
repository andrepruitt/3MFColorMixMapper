// UNCLASSIFIED
// Copyright (c) 2026 Salt City Software
/** @file Filament.hpp */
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
/** Validate optional per-slot profile details, including hidden slots. */
bool valid(const QJsonObject &aSlots);
/** Validated local snapshot of one upstream catalog. */
struct Catalog
{
   QDateTime mDate;
   QVector<QJsonObject> mRows;
   /** Decode a complete version-one snapshot or throw without changing the cache. */
   static Catalog parse(const QByteArray &aData, const QString &aSource);
   /** Compare upstream revisions and write newer snapshots atomically. */
   static bool install(const QString &aPath, const QString &aSource, const QByteArray &aData);
   /** Read a size-limited local database file. */
   static QByteArray read(const QString &aPath);
};
} // namespace Filament
} // namespace ColorMapper
#endif
// UNCLASSIFIED
