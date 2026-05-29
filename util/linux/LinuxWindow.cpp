//
// Copyright 2022 The ANGLE Project Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.
//

// LinuxWindow.cpp: Implementation of OSWindow::New for Linux

#include "util/OSWindow.h"

#include "common/system_utils.h"

#if defined(ANGLE_USE_WAYLAND)
#    include "wayland/WaylandWindow.h"
#endif

#if defined(ANGLE_USE_X11)
#    include "x11/X11Window.h"
#endif

// static
#if defined(ANGLE_USE_X11) || defined(ANGLE_USE_WAYLAND)
OSWindow *OSWindow::New(void *nativeDisplay)
{
#    if defined(ANGLE_USE_X11) && defined(ANGLE_USE_WAYLAND)
    // Break the X11/Wayland tie the same way the EGL backend does in
    // Display::GetPlatformTypeFromEnvironment(): a non-empty WAYLAND_DISPLAY
    // selects Wayland, so the window system matches the chosen ANGLE display
    // backend on mixed (X11 + Wayland) builds. X11-only sessions (e.g. Xvfb)
    // leave WAYLAND_DISPLAY unset, so X11 is still used there.
    const bool preferWayland = !angle::GetEnvironmentVar("WAYLAND_DISPLAY").empty();
    if (preferWayland && IsWaylandWindowAvailable())
    {
        return new WaylandWindow(nativeDisplay);
    }
    if (IsX11WindowAvailable())
    {
        return CreateX11Window();
    }
    if (IsWaylandWindowAvailable())
    {
        return new WaylandWindow(nativeDisplay);
    }
    return nullptr;
#    elif defined(ANGLE_USE_X11)
    if (IsX11WindowAvailable())
    {
        return CreateX11Window();
    }
    return nullptr;
#    elif defined(ANGLE_USE_WAYLAND)
    if (IsWaylandWindowAvailable())
    {
        return new WaylandWindow(nativeDisplay);
    }
    return nullptr;
#    endif
}
#endif
