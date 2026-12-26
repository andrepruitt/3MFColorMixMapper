// UNCLASSIFIED
// Copyright (c) 2026 Salt City Software
//------------------------------------------------------------------------------
/**
 * @file PaintCodec.hpp
 * @brief Declare the interface to decode and encode Prusa triangle paint records.
 * @date 2026-12-25
 *
 * @details Subdivisions and material assignments share a compact bit stream. Keep the read and write
 *    order consistent for split triangles.
 *
 * @param None. Inputs are documented on the individual functions.
 *
 * @return No file-level return value.
 */
//------------------------------------------------------------------------------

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
 * @details The version determines how the reader interprets larger material identifiers.
 *
 * @param aText Contents of the MmPaintingVersion metadata element.
 *
 * @return Paint encoding selected by the version metadata.
 * @throws std::runtime_error The version is not 0, 1 or 2.
 */
//------------------------------------------------------------------------------
Format version(const QString &aText);

//------------------------------------------------------------------------------
/**
 * @brief Consume one hexadecimal digit from the right end of the unread prefix.
 *
 * @details A malformed character cannot be interpreted as an inherited tool.
 *
 * @param aText Entire encoded triangle tree.
 * @param aCursor Current digit position, updated during decoding.
 *
 * @return Next hexadecimal digit read from the encoded tree.
 * @throws std::runtime_error The next digit is missing or is not hexadecimal.
 */
//------------------------------------------------------------------------------
int digit(const QString &aText, int &aCursor);

//------------------------------------------------------------------------------
/**
 * @brief Decode a terminal paint node after its first digit.
 *
 * @details Legacy EC and FC represent tools 17 and 18. Version 2 uses EC to introduce an extension
 *    byte. The caller advances through a shared record as each terminal value is consumed.
 *
 * @param aCode Encoded tool value.
 * @param aText Entire encoded triangle tree.
 * @param aCursor Current digit position, updated during decoding.
 * @param aFormat Paint encoding version.
 *
 * @return Tool number from 1 through 255, or zero for inherited paint.
 * @throws std::runtime_error The extension is truncated, malformed or exceeds tool 255.
 */
//------------------------------------------------------------------------------
int leaf(int aCode, const QString &aText, int &aCursor, Format aFormat);

//------------------------------------------------------------------------------
/**
 * @brief Append one leaf in traversal order.
 *
 * @details Reverse the complete tree once before writing XML. Extend the encoding only when required
 *    by the destination ID.
 *
 * @param aResult Destination paint string.
 * @param aTool Zero for inherited paint or a destination ID from 1 through 255.
 * @param aExtended Accumulated flag. Set to true for tools above 16 and never cleared here.
 *
 * @return None.
 * @throws std::runtime_error The destination is outside the supported range.
 */
//------------------------------------------------------------------------------
void append(QString &aResult, int aTool, bool &aExtended);
} // namespace PaintCodec
} // namespace ColorMapper

#endif // COLORMAPPER_PAINTCODEC_HPP

// UNCLASSIFIED
