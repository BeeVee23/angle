//
// Copyright 2025 The ANGLE Project Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.
//

// LatencyMarkers.h: Defines the LatencyMarkers class, a platform-agnostic
// interface for marking various stages in the frame rendering and presentation
// pipeline to aid in latency measurement.

#ifndef LIBANGLE_LATENCYMARKERS_H_
#define LIBANGLE_LATENCYMARKERS_H_

#include "common/PackedEnums.h"
#include "common/angleutils.h"

namespace angle
{

struct LatencyMarkerProviderImpl;

enum class LatencyMarker : uint8_t
{
    InputStart        = 0,
    InputEnd          = 1,
    SimulationStart   = 2,
    SimulationEnd     = 3,
    RenderSubmitStart = 4,
    RenderSubmitEnd   = 5,
    SleepStart        = 6,
    SleepEnd          = 7,
    PresentStart      = 8,
    PresentEnd        = 9,

    InvalidEnum = 10,
    EnumCount   = 10,
};

static inline constexpr LatencyMarker LatencyMarkerFromEGL(egl::LatencyMarker marker)
{
    switch (marker)
    {
        case egl::LatencyMarker::InputStart:
            return LatencyMarker::InputStart;
        case egl::LatencyMarker::InputEnd:
            return LatencyMarker::InputEnd;
        case egl::LatencyMarker::SimulationStart:
            return LatencyMarker::SimulationStart;
        case egl::LatencyMarker::SimulationEnd:
            return LatencyMarker::SimulationEnd;
        case egl::LatencyMarker::RenderSubmitStart:
            return LatencyMarker::RenderSubmitStart;
        case egl::LatencyMarker::RenderSubmitEnd:
            return LatencyMarker::RenderSubmitEnd;
        case egl::LatencyMarker::SleepStart:
            return LatencyMarker::SleepStart;
        case egl::LatencyMarker::SleepEnd:
            return LatencyMarker::SleepEnd;
        case egl::LatencyMarker::PresentStart:
            return LatencyMarker::PresentStart;
        case egl::LatencyMarker::PresentEnd:
            return LatencyMarker::PresentEnd;
        case egl::LatencyMarker::InvalidEnum:
            return LatencyMarker::InvalidEnum;
    }
    UNREACHABLE();
    return LatencyMarker::InvalidEnum;
}

class LatencyMarkerProvider : public angle::NonCopyable
{
  private:
    LatencyMarkerProviderImpl *mImpl;

  public:
    LatencyMarkerProvider();
    ~LatencyMarkerProvider();

    void latencyMark(LatencyMarker marker, uint64_t presentId);
};

}  // namespace angle

#endif
