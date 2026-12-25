// UNCLASSIFIED
// Copyright (c) 2026 Salt City Software
/**
 * @file ProjectWorker.cpp
 * @brief Run archive I/O against a private document snapshot.
 *
 * The GUI prepares the inputs in begin(). The worker checks cancellation at progress callbacks and
 * records a distinct stopped state. A late click after a successful save must not be reported as a
 * canceled write. Read the result only after joining the thread.
 */

#include "ProjectWorker.hpp"
#include "ObjSize.hpp"
#include <QMetaMethod>

namespace ColorMapper
{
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

Project ProjectWorker::takeResult()
{
   mEdits.clear();
   mMap.clear();
   mRack.clear();
   return std::move(mResult);
}

bool ProjectWorker::stopped() const
{
   return mStopped;
}

QString ProjectWorker::error() const
{
   return mError;
}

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

void ProjectWorker::answerObjSize(double aScale)
{
   mObjScale = aScale;
   mSizeReady.release();
}

double ProjectWorker::objScale(const ObjSize &aSize)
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
   return mObjScale;
}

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
