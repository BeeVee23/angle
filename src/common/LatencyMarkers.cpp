//
// Copyright 2025 The ANGLE Project Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.
//

// LatencyMarkers.cpp: Implements platform-agnostic stubs for the
// LatencyMarkers class

#include "common/LatencyMarkers.h"

#if !defined(ANGLE_PLATFORM_WINDOWS)

namespace rx
{

LatencyMarkers::LatencyMarkers() : mImpl(nullptr) {}

LatencyMarkers::~LatencyMarkers() {}

void LatencyMarkers::latencyMark(egl::LatencyMarker marker, uint64_t presentId) {}

}  // namespace rx

#endif
