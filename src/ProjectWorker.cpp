// UNCLASSIFIED
// Copyright (c) 2026 Salt City Software
//------------------------------------------------------------------------------
/**
 * @file ProjectWorker.cpp
 * @brief Run project operations outside the GUI thread.
 * @date 2026-12-25
 *
 * @details The GUI prepares the inputs in begin(). The worker checks cancellation at progress
 *    callbacks and records a distinct stopped state. A late click after a successful save must not be
 *    reported as a canceled write. Read the result only after joining the thread.
 *
 * @param None. Inputs are documented on the individual functions.
 *
 * @return No file-level return value.
 */
//------------------------------------------------------------------------------

#include "ProjectWorker.hpp"
#include "ObjSize.hpp"
#include <QMetaMethod>

namespace ColorMapper
{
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
void ProjectWorker::begin(const QString &aPath, const Project &aProject, const Mapping &aMap, const Palette &aRack,
                          const PartEdits &aEdits, int aPlate, const QJsonArray &aMixes)
{
   mSizeReady.tryAcquire(mSizeReady.available());
   mPlate = aPlate;
   mMixes = aMixes;
   mSaving = !aProject.mPath.isEmpty();
   mStopped = false;
   mMap = aMap;
   mRack = aRack;
   mEdits = aEdits;
   mPath = aPath;
   mError.clear();
   mResult = aProject;
   mLast = -1;
   mStage.clear();
   start();
}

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
Project ProjectWorker::takeResult()
{
   mEdits.clear();
   mMap.clear();
   mRack.clear();
   return std::move(mResult);
}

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
bool ProjectWorker::stopped() const
{
   return mStopped;
}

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
QString ProjectWorker::error() const
{
   return mError;
}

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
void ProjectWorker::report(int aPercent, const QString &aStage)
{
   // Check before suppressing duplicate progress. A long pass can spend many
   // callbacks at one percentage and still needs to respond to Cancel.
   if (isInterruptionRequested())
   {
      throw Canceled();
   }
   if (aPercent > mLast || (aPercent == mLast && aStage != mStage))
   {
      mLast = aPercent;
      mStage = aStage;
      emit progress(aPercent, aStage);
   }
}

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
void ProjectWorker::answerObjSize(double aScale, bool aYUp)
{
   mObjYUp = aYUp;
   mObjScale = aScale;
   mSizeReady.release();
}

//------------------------------------------------------------------------------
/**
 * @brief Await the GUI decision while remaining interruptible during shutdown.
 *
 * @details The worker waits for a GUI decision rather than constructing a dialog on the file thread.
 *
 * @param aSize Measured bounds and declared units.
 *
 * @return Scale in millimeters per OBJ unit.
 * @throws Canceled If the user declines or interrupts the import.
 */
//------------------------------------------------------------------------------
double ProjectWorker::objScale(ObjSize &aSize)
{
   if (!isSignalConnected(QMetaMethod::fromSignal(&ProjectWorker::objSizeRequested)))
   {
      return 1;
   }
   emit objSizeRequested(aSize.mExtent, aSize.mDeclared);
   // A blocking GUI connection can deadlock when the window closes and joins us.
   while (!mSizeReady.tryAcquire(1, 100))
   {
      if (isInterruptionRequested())
      {
         throw Canceled();
      }
   }
   if (mObjScale <= 0 || isInterruptionRequested())
   {
      throw Canceled();
   }
   aSize.mYUp = mObjYUp;
   return mObjScale;
}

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
void ProjectWorker::run()
{
   try
   {
      if (mSaving)
      {
         mResult.save(mPath, mMap, mRack, mEdits, this, mMixes);
      }
      else
      {
         mResult = Project::load(mPath, this, mPlate);
      }
   }
   catch (const Canceled &)
   {
      mStopped = true;
   }
   catch (const std::exception &tE)
   {
      mError = QString::fromUtf8(tE.what());
   }
   catch (...)
   {
      mError = "Unexpected error while processing the project.";
   }
}
} // namespace ColorMapper

// UNCLASSIFIED
