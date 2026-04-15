// Copyright 2026 The ANGLE Project Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef COMMON_RAW_PTR_EXCLUSION_H_
#define COMMON_RAW_PTR_EXCLUSION_H_

#if defined(ANGLE_USE_PARTITION_ALLOC)
#    include "partition_alloc/pointers/raw_ptr_exclusion.h"
#else

#    define RAW_PTR_EXCLUSION

#endif  // ANGLE_USE_PARTITION_ALLOC

#endif  // COMMON_RAW_PTR_EXCLUSION_H_
