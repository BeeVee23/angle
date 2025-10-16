//
// Copyright 2025 The ANGLE Project Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.
//

// LatencyMarkers_win32.cpp: Implements use of the PresentMon ETW provider for
// latency marking

#include "common/LatencyMarkers.h"

#ifdef ANGLE_PLATFORM_WINDOWS

#    include <PresentMonProvider.h>

namespace angle
{

struct LatencyMarkerProviderImpl
{
    PresentMonProvider *mProvider;
};

LatencyMarkerProvider::LatencyMarkerProvider() : mImpl(new LatencyMarkerProviderImpl())
{
    mImpl->mProvider = PresentMonProvider_Initialize();
}

LatencyMarkerProvider::~LatencyMarkerProvider()
{
    if (mImpl && mImpl->mProvider)
    {
        PresentMonProvider_ShutDown(mImpl->mProvider);
    }
    delete mImpl;
    mImpl = nullptr;
}

void LatencyMarkerProvider::latencyMark(LatencyMarker marker, uint64_t presentId)
{
    if (!mImpl || !mImpl->mProvider)
    {
        return;
    }

    const uint32_t presentId32         = static_cast<uint32_t>(presentId);
    PresentMonProvider *const provider = mImpl->mProvider;

    switch (marker)
    {
        case LatencyMarker::InputStart:
            PresentMonProvider_Application_InputSample(provider, presentId32,
                                                       PresentMonProvider_Input_NotSpecified);
            break;
        case LatencyMarker::SimulationStart:
            PresentMonProvider_Application_SimulationStart(provider, presentId32);
            break;
        case LatencyMarker::SimulationEnd:
            PresentMonProvider_Application_SimulationEnd(provider, presentId32);
            break;
        case LatencyMarker::RenderSubmitStart:
            PresentMonProvider_Application_RenderSubmitStart(provider, presentId32);
            break;
        case LatencyMarker::RenderSubmitEnd:
            PresentMonProvider_Application_RenderSubmitEnd(provider, presentId32);
            break;
        case LatencyMarker::SleepStart:
            PresentMonProvider_Application_SleepStart(provider, presentId32);
            break;
        case LatencyMarker::SleepEnd:
            PresentMonProvider_Application_SleepEnd(provider, presentId32);
            break;
        case LatencyMarker::PresentStart:
            PresentMonProvider_Application_PresentStart(provider, presentId32);
            break;
        case LatencyMarker::PresentEnd:
            // We subtract 1 from presentId here because we increment
            // mPresentID after each swap, and this marker is referring to
            // the end of present for the previous frame.
            PresentMonProvider_Application_PresentEnd(provider, presentId32 - 1u);
            break;
        default:
            break;
    }
}

}  // namespace angle

#endif
