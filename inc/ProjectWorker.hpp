// UNCLASSIFIED
// Copyright (c) 2026 Salt City Software
/** @file ProjectWorker.hpp */

#ifndef COLORMAPPER_PROJECTWORKER_HPP
#define COLORMAPPER_PROJECTWORKER_HPP

#include "Project.hpp"
#include <QThread>
#include <QSemaphore>

namespace ColorMapper
{
/** The worker uses a private snapshot. The GUI reads the result after wait(). */
class ProjectWorker : public QThread, private LoadProgress
{
   Q_OBJECT
public:
   //------------------------------------------------------------------------------
   /**
    * @brief Start a load with a default project or a save with an existing project snapshot.
    *
    * @param aPath Input filename when loading or destination filename when saving.
    * @param aProject Empty for a load. A nonempty source path selects a save.
    * @param aMap Source-to-destination assignments.
    * @param aRack Physical slot colors.
    * @param aEdits Per-leaf overrides.
    * @param aPlate Negative to request a plate list, zero for the default or a positive plate ID.
    * @param aMixes Ordered virtual tool recipes.
    */
   //------------------------------------------------------------------------------
   void begin(const QString &aPath, const Project &aProject = Project(), const Mapping &aMap = Mapping(),
              const Palette &aRack = Palette(), const PartEdits &aEdits = PartEdits(), int aPlate = -1,
              const QJsonArray &aMixes = QJsonArray());

   //------------------------------------------------------------------------------
   /**
    * @brief Transfer the worker snapshot after the GUI has waited for completion.
    *
    * @return Completed project transferred to the GUI thread.
    */
   //------------------------------------------------------------------------------
   Project takeResult();

   //------------------------------------------------------------------------------
   /**
    * @brief Distinguish a cancellation honored by the worker from a late request.
    *
    * @return True if the last operation was interrupted.
    */
   //------------------------------------------------------------------------------
   bool stopped() const;

   //------------------------------------------------------------------------------
   /**
    * @brief Read the failure message after the worker finishes.
    *
    * @return Worker error text or an empty string on success.
    */
   //------------------------------------------------------------------------------
   QString error() const;

   //------------------------------------------------------------------------------
   /**
    * @brief Resume the pending OBJ import after the dialog closes.
    *
    * @param aScale Uniform multiplier, or zero to cancel.
    */
   //------------------------------------------------------------------------------
   void answerObjSize(double aScale);

signals:
   //------------------------------------------------------------------------------
   /**
    * @brief Ask the GUI to size a parsed OBJ before its geometry is serialized.
    *
    * @param aExtent Bounds in source units.
    * @param aDeclared Unit symbol from a file comment, if present.
    */
   //------------------------------------------------------------------------------
   void objSizeRequested(QVector3D aExtent, QString aDeclared);

   //------------------------------------------------------------------------------
   /**
    * @brief Notify the GUI about completed work.
    *
    * @param aPercent Progress from 0 to 100.
    * @param aStage Description of the current operation.
    */
   //------------------------------------------------------------------------------
   void progress(int aPercent, const QString &aStage);

private:
   struct Canceled
   {
   };
   QSemaphore mSizeReady;
   double mObjScale = 1;

   //------------------------------------------------------------------------------
   /**
    * @brief Await the GUI decision while remaining interruptible during shutdown.
    *
    * @param aSize Measured bounds and declared units.
    * @return Scale in millimeters per OBJ unit.
    * @throws Canceled If the user declines or interrupts the import.
    */
   //------------------------------------------------------------------------------
   double objScale(const ObjSize &aSize) override;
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

   //------------------------------------------------------------------------------
   /**
    * @brief Check interruption even when the progress percentage has not advanced.
    *
    * @param aPercent Progress from 0 to 100.
    * @param aStage Description of the current operation.
    * @throws Canceled If the worker has received an interruption request.
    */
   //------------------------------------------------------------------------------
   void report(int aPercent, const QString &aStage) override;

   //------------------------------------------------------------------------------
   /**
    * @brief Perform the requested archive operation on the worker thread.
    */
   //------------------------------------------------------------------------------
   void run() override;
};
} // namespace ColorMapper

#endif // COLORMAPPER_PROJECTWORKER_HPP

// UNCLASSIFIED
