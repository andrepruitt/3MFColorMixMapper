// UNCLASSIFIED
// Copyright (c) 2026 Salt City Software
/** @file ProjectWorker.hpp */

#ifndef COLORMAPPER_PROJECTWORKER_HPP
#define COLORMAPPER_PROJECTWORKER_HPP

#include "Project.hpp"
#include <QThread>

namespace ColorMapper
{
/** The worker uses a private snapshot. The GUI reads the result after wait(). */
class ProjectWorker : public QThread, private LoadProgress
{
   Q_OBJECT
public:
   /**
    * Start a load or save with a private copy of the document state.
    * @param aPath File path.
    * @param aProject Project being processed.
    * @param aMap Source-to-destination assignments.
    * @param aRack Physical slot colors.
    * @param aEdits Per-leaf overrides.
    * @param aPlate Build plate ID or selection mode.
    * @param aMixes Ordered virtual tool recipes.
    */
   void begin(const QString &aPath, const Project &aProject = Project(), const Mapping &aMap = Mapping(),
              const Palette &aRack = Palette(), const PartEdits &aEdits = PartEdits(), int aPlate = -1,
              const QJsonArray &aMixes = QJsonArray());

   /**
    * @return Completed project transferred to the GUI thread.
    */
   Project takeResult();
   /**
    * @return True if the last operation was interrupted.
    */
   bool stopped() const;
   /**
    * @return Worker error text or an empty string on success.
    */
   QString error() const;

signals:
   /**
    * Notify the GUI about completed work.
    * @param aPercent Progress from 0 to 100.
    * @param aStage Description of the current operation.
    */
   void progress(int aPercent, const QString &aStage);

private:
   struct Canceled
   {
   };
   QString mPath, mError;
   Project mResult;
   int mPlate = -1;
   Mapping mMap;
   Palette mRack;
   QJsonArray mMixes;
   PartEdits mEdits;
   bool mSaving = false, mStopped = false;
   int mLast = -1;
   QString mStage;

   /**
    * Report progress and honor any pending interruption.
    * @param aPercent Progress from 0 to 100.
    * @param aStage Description of the current operation.
    */
   void report(int aPercent, const QString &aStage) override;

   /**
    * Perform the requested archive operation on the worker thread.
    */
   void run() override;
};
} // namespace ColorMapper

#endif // COLORMAPPER_PROJECTWORKER_HPP

// UNCLASSIFIED
