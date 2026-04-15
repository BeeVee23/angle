// Copyright 2026 The ANGLE Project Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "tests/test_utils/PartitionAllocSupport.h"

#if defined(ANGLE_USE_PARTITION_ALLOC)
#    if defined(__clang__)
#        pragma GCC diagnostic push
#        pragma GCC diagnostic ignored "-Wgnu-statement-expression-from-macro-expansion"
#        pragma GCC diagnostic ignored "-Wzero-length-array"
#    endif
#    include "partition_alloc/shim/allocator_shim.h"
#    include "partition_alloc/shim/allocator_shim_default_dispatch_to_partition_alloc.h"
#    if defined(__clang__)
#        pragma GCC diagnostic pop
#    endif
#endif

namespace angle
{
void InitializePartitionAllocForTesting()
{
#if defined(ANGLE_USE_PARTITION_ALLOC)
    // We enable PartitionAlloc for tests and benchmarks (e.g. angle_perftests, angle_trace_tests)
    // that use this TestSuite. This is useful to get metrics that are closer to the behavior
    // of ANGLE when embedded in Chrome.
    allocator_shim::ConfigurePartitionsForTesting();
#endif
}
}  // namespace angle
