//
// Copyright 2019 The ANGLE Project Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.
//
// Timer.cpp: Implementation of a high precision timer class.
//

#include "util/Timer.h"

#include "common/debug.h"
#include "common/system_utils.h"

Timer::Timer()
    : mRunning(false),
      mCpuTimePaused(false),
      mStartTime(0.0),
      mStopTime(0.0),
      mStartCpuTime(0.0),
      mStopCpuTime(0.0),
      mPauseCpuTime(0.0),
      mCpuTimePauseDuration(0.0)
{}

void Timer::start()
{
    ASSERT(!mRunning);
    ASSERT(!mCpuTimePaused);
    mStartTime            = angle::GetCurrentSystemTime();
    mStartCpuTime         = angle::GetCurrentProcessCpuTime();
    mCpuTimePauseDuration = 0.0;
    mRunning              = true;
}

void Timer::restart()
{
    mRunning       = false;
    mCpuTimePaused = false;
    start();
}

void Timer::stop()
{
    ASSERT(mRunning);
    ASSERT(!mCpuTimePaused);
    mStopTime    = angle::GetCurrentSystemTime();
    mStopCpuTime = angle::GetCurrentProcessCpuTime();
    mRunning     = false;
}

void Timer::pauseCpuTime()
{
    ASSERT(mRunning);
    ASSERT(!mCpuTimePaused);
    mPauseCpuTime  = angle::GetCurrentProcessCpuTime();
    mCpuTimePaused = true;
}

void Timer::resumeCpuTime(double maxPauseDuration)
{
    ASSERT(mRunning);
    ASSERT(mCpuTimePaused);
    const double pauseDuration = angle::GetCurrentProcessCpuTime() - mPauseCpuTime;
    mCpuTimePauseDuration += std::min(pauseDuration, maxPauseDuration);
    mCpuTimePaused = false;
}

double Timer::getElapsedWallClockTime() const
{
    double endTime;
    if (mRunning)
    {
        endTime = angle::GetCurrentSystemTime();
    }
    else
    {
        endTime = mStopTime;
    }

    return endTime - mStartTime;
}

double Timer::getElapsedCpuTime() const
{
    double endTime;
    if (mRunning)
    {
        endTime = mCpuTimePaused ? mPauseCpuTime : angle::GetCurrentProcessCpuTime();
    }
    else
    {
        ASSERT(!mCpuTimePaused);
        endTime = mStopCpuTime;
    }

    return endTime - mStartCpuTime - mCpuTimePauseDuration;
}
