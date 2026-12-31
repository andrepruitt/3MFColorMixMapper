// UNCLASSIFIED
//------------------------------------------------------------------------------
/**
 * @file StoreAccess.hpp
 * @brief Mac App Store access to companion files and atomic output folders.
 * @date 2026-12-27
 * @details Only the sandboxed build calls this GUI-thread interface.
 * @param None.
 * @return No file-level return value.
 */
//------------------------------------------------------------------------------
#pragma once
class QWidget;
class QMenu;
class QString;

namespace ColorMapper
{
namespace StoreAccess
{
bool prepareInput(QWidget *aOwner, const QString &aFile);
bool prepareOutput(QWidget *aOwner, const QString &aFile);
void addHelp(QWidget *aOwner, QMenu *aMenu);
void finishOutput();
}
}
