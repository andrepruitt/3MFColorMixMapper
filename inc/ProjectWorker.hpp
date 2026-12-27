// UNCLASSIFIED
// Copyright (c) 2026 Salt City Software
//------------------------------------------------------------------------------
/**
 * @file ProjectWorker.hpp
 * @brief Declare the interface to run project operations outside the GUI thread.
 * @date 2026-12-25
 *
 * @details The worker operates on a document snapshot. Completion, cancellation and failure must
 *    remain distinguishable when the GUI collects the result.
 *
 * @param None. Inputs are documented on the individual functions.
 *
 * @return No file-level return value.
 */
//------------------------------------------------------------------------------

#ifndef COLORMAPPER_PROJECTWORKER_HPP
#define COLORMAPPER_PROJECTWORKER_HPP

#include "Project.hpp"
#include <QThread>
#include <QSemaphore>

namespace ColorMapper
{
//------------------------------------------------------------------------------
/**
 * @brief The worker uses a private snapshot.
 *
 * @details The GUI reads the result after wait().
 *
 * @param None.
 *
 * @return Not applicable to a type declaration.
 */
//------------------------------------------------------------------------------
class ProjectWorker : public QThread, private LoadProgress
{
   Q_OBJECT
public:
   //------------------------------------------------------------------------------
   /**
    * @brief Start a load with a default project or a save with an existing project snapshot.
    *
    * @details Copy the active document and edit state before starting the thread.
    *
    * @param aPath Input filename when loading or destination filename when saving.
    * @param aProject Empty for a load. A nonempty source path selects a save.
    * @param aMap Source-to-destination assignments.
    * @param aRack Physical slot colors.
    * @param aEdits Per-leaf overrides.
    * @param aPlate Negative to request a plate list, zero for the default or a positive plate ID.
    * @param aMixes Ordered virtual tool recipes.
    *
    * @return None.
    */
   //------------------------------------------------------------------------------
   void begin(const QString &aPath, const Project &aProject = Project(), const Mapping &aMap = Mapping(),
              const Palette &aRack = Palette(), const PartEdits &aEdits = PartEdits(), int aPlate = -1,
              const QJsonArray &aMixes = QJsonArray());

   //------------------------------------------------------------------------------
   /**
    * @brief Transfer the worker snapshot after the GUI has waited for completion.
    *
    * @details The GUI collects ownership after the worker has finished.
    *
    * @param None.
    *
    * @return Completed project transferred to the GUI thread.
    */
   //------------------------------------------------------------------------------
   Project takeResult();

   //------------------------------------------------------------------------------
   /**
    * @brief Distinguish a cancellation honored by the worker from a late request.
    *
    * @details An interrupted operation is reported separately from a malformed project.
    *
    * @param None.
    *
    * @return True if the last operation was interrupted.
    */
   //------------------------------------------------------------------------------
   bool stopped() const;

   //------------------------------------------------------------------------------
   /**
    * @brief Read the failure message after the worker finishes.
    *
    * @details The diagnostic can be displayed after the thread returns without accessing its local
    *    exceptions.
    *
    * @param None.
    *
    * @return Worker error text or an empty string on success.
    */
   //------------------------------------------------------------------------------
   QString error() const;

   //------------------------------------------------------------------------------
   /**
    * @brief Resume the pending OBJ import after the dialog closes.
    *
    * @details Store the scale before waking the worker so it cannot observe the previous answer.
    *
    * @param aYUp Rotate the original Y axis onto positive Z.
    * @param aScale Uniform multiplier, or zero to cancel.
    *
    * @return None.
    */
   //------------------------------------------------------------------------------
   void answerObjSize(double aScale, bool aYUp);

signals:
   //------------------------------------------------------------------------------
   /**
    * @brief Ask the GUI to size a parsed OBJ before its geometry is serialized.
    *
    * @details The GUI must return an answer even when the sizing dialog is canceled.
    *
    * @param aExtent Bounds in source units.
    * @param aDeclared Unit symbol from a file comment, if present.
    *
    * @return None.
    */
   //------------------------------------------------------------------------------
   void objSizeRequested(QVector3D aExtent, QString aDeclared);

   //------------------------------------------------------------------------------
   /**
    * @brief Notify the GUI about completed work.
    *
    * @details The GUI updates its progress display without accessing the worker's private project.
    *
    * @param aPercent Progress from 0 to 100.
    * @param aStage Description of the current operation.
    *
    * @return None.
    */
   //------------------------------------------------------------------------------
   void progress(int aPercent, const QString &aStage);

private:
   //------------------------------------------------------------------------------
   /**
    * @brief Cancellation marker that distinguishes a user request from a failed operation.
    *
    * @details Catch this marker separately from parse and I/O errors so expected interruption is not
    *    reported as corruption.
    *
    * @param None.
    *
    * @return Not applicable to a type declaration.
    */
   //------------------------------------------------------------------------------
   struct Canceled
   {
   };
   QSemaphore mSizeReady;
   double mObjScale = 1;
   bool mObjYUp = false;

   //------------------------------------------------------------------------------
   /**
    * @brief Await the GUI decision while remaining interruptible during shutdown.
    *
    * @details The worker waits for a GUI decision rather than constructing a dialog on the file
    *    thread.
    *
    * @param aSize Measured bounds and declared units.
    *
    * @return Scale in millimeters per OBJ unit.
    * @throws Canceled If the user declines or interrupts the import.
    */
   //------------------------------------------------------------------------------
   double objScale(ObjSize &aSize) override;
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
    * @details The callback doubles as a cancellation checkpoint during long archive operations.
    *
    * @param aPercent Progress from 0 to 100.
    * @param aStage Description of the current operation.
    *
    * @return None.
    * @throws Canceled If the worker has received an interruption request.
    */
   //------------------------------------------------------------------------------
   void report(int aPercent, const QString &aStage) override;

   //------------------------------------------------------------------------------
   /**
    * @brief Perform the requested archive operation on the worker thread.
    *
    * @details Opening and saving share failure reporting but produce different result states.
    *
    * @param None.
    *
    * @return None.
    */
   //------------------------------------------------------------------------------
   void run() override;
};
} // namespace ColorMapper

#endif // COLORMAPPER_PROJECTWORKER_HPP

// UNCLASSIFIED
