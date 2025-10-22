//
// Copyright 2019 The ANGLE Project Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.
//
// Timer.cpp: Implementation of a high precision timer class.
//

#include "util/Timer.h"

#include "common/system_utils.h"

Timer::Timer()
    : mRunning(false),
      mCpuTimePaused(false),
      mStartTime(0.0),
      mStopTime(0.0),
      mStartCpuTime(0.0),
      mStopCpuTime(0.0),
      mPauseCpuTime(0.0)
{}

void Timer::start()
{
    mStartTime     = angle::GetCurrentSystemTime();
    mStartCpuTime  = angle::GetCurrentProcessCpuTime();
    mCpuTimePaused = false;
    mRunning       = true;
}

void Timer::stop()
{
    if (mRunning)
    {
        mStopTime    = angle::GetCurrentSystemTime();
        mStopCpuTime = angle::GetCurrentProcessCpuTime();
        if (mCpuTimePaused)
        {
            mStartCpuTime += mStopCpuTime - mPauseCpuTime;
            mCpuTimePaused = false;
        }
        mRunning = false;
    }
}

void Timer::pauseCpuTime()
{
    if (mRunning && !mCpuTimePaused)
    {
        mPauseCpuTime  = angle::GetCurrentProcessCpuTime();
        mCpuTimePaused = true;
    }
}

void Timer::resumeCpuTime()
{
    if (mCpuTimePaused)
    {
        // Adjust the start time to exclude the paused duration from the difference.
        mStartCpuTime += angle::GetCurrentProcessCpuTime() - mPauseCpuTime;
        mCpuTimePaused = false;
    }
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
        endTime = mStopCpuTime;
    }

    return endTime - mStartCpuTime;
}
