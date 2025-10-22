//
// Copyright 2019 The ANGLE Project Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.
//

#ifndef SAMPLE_UTIL_TIMER_H
#define SAMPLE_UTIL_TIMER_H

#include <limits>

class Timer final
{
  public:
    Timer();
    ~Timer() {}

    // Use start() and stop() to record the duration and use getElapsedWallClockTime() to query that
    // duration.  If getElapsedWallClockTime() is called in between, it will report the elapsed time
    // since start().
    void start();
    void stop();
    void pauseCpuTime();
    void resumeCpuTime(double maxPauseDuration = std::numeric_limits<double>::max());
    double getElapsedWallClockTime() const;
    double getElapsedCpuTime() const;

  private:
    bool mRunning;
    bool mCpuTimePaused;
    double mStartTime;
    double mStopTime;
    double mStartCpuTime;
    double mStopCpuTime;
    double mPauseCpuTime;
    double mCpuTimePauseDuration;
};

#endif  // SAMPLE_UTIL_TIMER_H
