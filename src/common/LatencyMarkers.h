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

namespace rx
{

struct LatencyMarkerImpl;

class LatencyMarkers : public angle::NonCopyable
{
  private:
    LatencyMarkerImpl *mImpl;

  public:
    LatencyMarkers();
    ~LatencyMarkers();

    void latencyMark(egl::LatencyMarker marker, uint64_t presentId);
};

}  // namespace rx

#endif
