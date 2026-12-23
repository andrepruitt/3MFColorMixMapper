// UNCLASSIFIED
// Copyright (c) 2026 Salt City Software
/** @file PaintCodec.hpp */

#ifndef COLORMAPPER_PAINTCODEC_HPP
#define COLORMAPPER_PAINTCODEC_HPP

#include <QString>
#include <stdexcept>

namespace ColorMapper
{
/** Triangle strings store the root at the right. Only leaf states use the
 * extended format. Split orientation and child ordering are independent. */
namespace PaintCodec
{
enum Format
{
   Legacy,
   Extended,
   Studio
};

/**
 * @param aText Text to process.
 * @return Paint encoding selected by the version metadata.
 */
Format version(const QString &aText);

/**
 * @param aText Text to process.
 * @param aCursor Current digit position, updated during decoding.
 * @return Next hexadecimal digit read from the encoded tree.
 */
int digit(const QString &aText, int &aCursor);

/**
 * Decode a leaf after its first digit. Old Mapper projects used EC and FC
 * for 17 and 18. Prusa painting version 2 reserves EC for a following byte.
 * @param aCode Encoded tool value.
 * @param aText Text to process.
 * @param aCursor Current digit position, updated during decoding.
 * @param aFormat Paint encoding version.
 * @return Decoded tool ID.
 */
int leaf(int aCode, const QString &aText, int &aCursor, Format aFormat);

/**
 * Append in traversal order. The caller reverses the complete tree once.
 * @param aResult Destination paint string.
 * @param aTool One-based tool ID.
 * @param aExtended Set when extended encoding is needed.
 */
void append(QString &aResult, int aTool, bool &aExtended);
} // namespace PaintCodec
} // namespace ColorMapper

#endif // COLORMAPPER_PAINTCODEC_HPP

// UNCLASSIFIED
