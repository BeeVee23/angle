//
// Copyright 2019 The ANGLE Project Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.
//
// trace.h: Wrappers for ANGLE trace event functions.
//

#ifndef LIBANGLE_TRACE_H_
#define LIBANGLE_TRACE_H_

#if defined(ANGLE_ENABLE_PLATFORM_TRACE_EVENTS)
#    if defined(ANGLE_USE_PERFETTO)

// Enable legacy trace event macros (e.g., TRACE_EVENT{0,1,2}).
#        define PERFETTO_ENABLE_LEGACY_TRACE_EVENTS 1

#        include "common/base/anglebase/trace_event/trace_categories.h"
#        include "perfetto/tracing/string_helpers.h"
#        include "perfetto/tracing/track_event.h"
#        include "perfetto/tracing/track_event_legacy.h"

#        define ANGLE_TRACE_EVENT_BEGIN(category, ...) TRACE_EVENT_BEGIN(category, ##__VA_ARGS__)
#        define ANGLE_TRACE_EVENT_END(category, ...) TRACE_EVENT_END(category, ##__VA_ARGS__)
#        define ANGLE_TRACE_EVENT_INSTANT(category, ...) \
            TRACE_EVENT_INSTANT(category, ##__VA_ARGS__)
#        define ANGLE_TRACE_EVENT(category, ...) TRACE_EVENT(category, ##__VA_ARGS__)

#    else

#        include <platform/PlatformMethods.h>
#        include "common/base/anglebase/trace_event/trace_event.h"

// TODO: Pass platform directly to these methods. http://anglebug.com/42260698
#        define ANGLE_TRACE_EVENT_BEGIN(CATEGORY, EVENT, ...) \
            TRACE_EVENT_BEGIN(ANGLEPlatformCurrent(), CATEGORY, EVENT, ##__VA_ARGS__)

#        define ANGLE_TRACE_EVENT_END(CATEGORY, EVENT, ...) \
            TRACE_EVENT_END(ANGLEPlatformCurrent(), CATEGORY, EVENT, ##__VA_ARGS__)

#        define ANGLE_TRACE_EVENT_INSTANT(CATEGORY, EVENT, ...) \
            TRACE_EVENT_INSTANT(ANGLEPlatformCurrent(), CATEGORY, EVENT, ##__VA_ARGS__)

#        define ANGLE_TRACE_EVENT(CATEGORY, EVENT, ...) \
            TRACE_EVENT(ANGLEPlatformCurrent(), CATEGORY, EVENT, ##__VA_ARGS__)

#    endif  // !defined(V8_USE_PERFETTO)

#else  // !defined(ANGLE_ENABLE_PLATFORM_TRACE_EVENTS)

#    define ANGLE_TRACE_EVENT_BEGIN(CATEGORY, EVENT, ...) ((void)0)
#    define ANGLE_TRACE_EVENT_END(CATEGORY, EVENT, ...) ((void)0)
#    define ANGLE_TRACE_EVENT_INSTANT(CATEGORY, EVENT, ...) ((void)0)
#    define ANGLE_TRACE_EVENT(CATEGORY, EVENT, ...) ((void)0)

#endif  // defined(ANGLE_ENABLE_PLATFORM_TRACE_EVENTS)

// Deprecated, use ANGLE_TRACE_EVENT_BEGIN
#define ANGLE_TRACE_EVENT_BEGIN0(CATEGORY, EVENT) ANGLE_TRACE_EVENT_BEGIN(CATEGORY, EVENT)
// Deprecated, use ANGLE_TRACE_EVENT_END
#define ANGLE_TRACE_EVENT_END0(CATEGORY) ANGLE_TRACE_EVENT_END(CATEGORY)
// Deprecated, use ANGLE_TRACE_EVENT_INSTANT
#define ANGLE_TRACE_EVENT_INSTANT0(CATEGORY, EVENT) ANGLE_TRACE_EVENT_INSTANT(CATEGORY, EVENT)
// Deprecated, use ANGLE_TRACE_EVENT
#define ANGLE_TRACE_EVENT0(CATEGORY, EVENT) ANGLE_TRACE_EVENT(CATEGORY, EVENT)
// Deprecated, use ANGLE_TRACE_EVENT
#define ANGLE_TRACE_EVENT1(CATEGORY, EVENT, NAME, VAL) ANGLE_TRACE_EVENT(CATEGORY, EVENT, NAME, VAL)

#endif  // LIBANGLE_TRACE_H_
