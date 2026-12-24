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

//------------------------------------------------------------------------------
/**
 * @brief Interpret Prusa painting metadata before decoding any leaves.
 *
 * @param aText Contents of the MmPaintingVersion metadata element.
 * @return Paint encoding selected by the version metadata.
 * @throws std::runtime_error The version is not 0, 1 or 2.
 */
//------------------------------------------------------------------------------
Format version(const QString &aText);

//------------------------------------------------------------------------------
/**
 * @brief Consume one hexadecimal digit from the right end of the unread prefix.
 *
 * @param aText Entire encoded triangle tree.
 * @param aCursor Current digit position, updated during decoding.
 * @return Next hexadecimal digit read from the encoded tree.
 * @throws std::runtime_error The next digit is missing or is not hexadecimal.
 */
//------------------------------------------------------------------------------
int digit(const QString &aText, int &aCursor);

//------------------------------------------------------------------------------
/**
 * @brief Decode a terminal paint node after its first digit. Legacy EC and FC represent tools 17 and 18.
 *    Version 2 uses EC to introduce an extension byte.
 *
 * @param aCode Encoded tool value.
 * @param aText Entire encoded triangle tree.
 * @param aCursor Current digit position, updated during decoding.
 * @param aFormat Paint encoding version.
 * @return Tool number from 1 through 255, or zero for inherited paint.
 * @throws std::runtime_error The extension is truncated, malformed or exceeds tool 255.
 */
//------------------------------------------------------------------------------
int leaf(int aCode, const QString &aText, int &aCursor, Format aFormat);

//------------------------------------------------------------------------------
/**
 * @brief Append one leaf in traversal order. Reverse the complete tree once before writing XML.
 *
 * @param aResult Destination paint string.
 * @param aTool Zero for inherited paint or a destination ID from 1 through 255.
 * @param aExtended Accumulated flag. Set to true for tools above 16 and never cleared here.
 * @throws std::runtime_error The destination is outside the supported range.
 */
//------------------------------------------------------------------------------
void append(QString &aResult, int aTool, bool &aExtended);
} // namespace PaintCodec
} // namespace ColorMapper

#endif // COLORMAPPER_PAINTCODEC_HPP

// UNCLASSIFIED
