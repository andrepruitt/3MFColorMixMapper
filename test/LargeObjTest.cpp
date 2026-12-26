// UNCLASSIFIED
// Copyright (c) 2026 Salt City Software
//------------------------------------------------------------------------------
/**
 * @file LargeObjTest.cpp
 * @brief Exercise the optional large OBJ round trip.
 * @date 2026-12-25
 *
 * @details The fixture is supplied by the caller so routine builds do not require a multi-million-face
 *    model.
 *
 * @param None. Inputs are documented on the individual functions.
 *
 * @return No file-level return value.
 */
//------------------------------------------------------------------------------

#include "Project.hpp"
#include <QCoreApplication>
#include <QDebug>
#include <QTemporaryDir>
#include <exception>

//------------------------------------------------------------------------------
/**
 * @brief Exercise OBJ conversion, paint expansion and verified Prusa export.
 *
 * @details Supply a large asset explicitly rather than adding it to the routine test fixtures.
 *
 * @param aCount Argument count including the executable.
 * @param aValues Path to a large colored OBJ after the executable name.
 *
 * @return Zero when the converted project reopens with every face intact.
 */
//------------------------------------------------------------------------------
int main(int aCount, char **aValues)
{
   using namespace ColorMapper;
   QCoreApplication tApp(aCount, aValues);
   // Keep temporary files scoped to this operation so failures also clean them up.
   QTemporaryDir tDir;
   if (tApp.arguments().size() != 2 || !tDir.isValid())
   {
      return 1;
   }
   try
   {
      const Project tSource = Project::load(tApp.arguments().at(1));
      const int tTriangles = tSource.mConvertedModel.count("<triangle ");
      const int tFaces = tSource.mScene.mFaces.size();
      qInfo() << tTriangles << "mesh triangles," << tFaces << "preview faces";
      if (tSource.mFormat != Project::Wavefront || tTriangles <= 3000000 || tFaces < tTriangles ||
          tSource.mColors.isEmpty())
      {
         qCritical() << "Use a colored OBJ with over three million triangles.";
         return 1;
      }
      const Palette tRack{{1, Qt::black}, {2, Qt::blue}, {3, Qt::yellow}, {4, Qt::red},
                          {5, Qt::cyan}, {6, Qt::green}, {7, QColor("#d2b48c")}, {8, Qt::white}};
      const Mapping tMap = Project::match(tSource.previewColors(), tRack);
      const QString tPath = tDir.filePath("roundtrip.3mf");
      // Project::save also checks the positions and tool assigned to each leaf.
      tSource.save(tPath, tMap, tRack);
      const Project tSaved = Project::load(tPath);
      if (tSaved.mFormat != Project::Prusa || tSaved.mScene.mFaces.size() != tFaces || tSaved.mColors != tRack)
      {
         qCritical() << "Reopened project differs from the preview." << tSaved.mScene.mWarning;
         return 1;
      }
   }
   catch (const std::exception &aError)
   {
      qCritical() << aError.what();
      return 1;
   }
   return 0;
}

// UNCLASSIFIED
