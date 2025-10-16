//
// Copyright 2025 The ANGLE Project Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.
//

// LatencyMarker.cpp: Implements platform-agnostic stubs for the
// LatencyMarkerProvider class

#include "common/LatencyMarkers.h"

#if !defined(ANGLE_PLATFORM_WINDOWS)

namespace angle
{

LatencyMarkerProvider::LatencyMarkerProvider() : mImpl(nullptr)
{
    // Mark mImpl as used to avoid compiler warnings.
    (void)mImpl;
}

LatencyMarkerProvider::~LatencyMarkerProvider() {}

void LatencyMarkerProvider::latencyMark(LatencyMarker marker, uint64_t presentId) {}

}  // namespace angle

#endif
