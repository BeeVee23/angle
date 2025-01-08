//
// Copyright 2022 The ANGLE Project Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.
//

// WaylandWindow.cpp: Implementation of OSWindow for Wayland

#ifdef UNSAFE_BUFFERS_BUILD
#    pragma allow_unsafe_buffers
#endif

#include "util/linux/wayland/WaylandWindow.h"
#include <cerrno>
#include <cstring>

// C++ workaround for Wayland macro
#define WL_ARRAY_FOR_EACH(pos, array, type) \
    for (pos = (type)(array)->data;         \
         (const char *)pos < ((const char *)(array)->data + (array)->size); (pos)++)

// one connection to compositor per process.
static struct wl_display *gDisplay = nullptr;
static bool gLocalDisplay          = false;

WaylandWindow::WaylandWindow(void *nativeDisplay)
    : mCompositor{nullptr}, mSurface{nullptr}, mWindow{nullptr}
{
    if (nativeDisplay != nullptr)
    {
        if (gDisplay != nullptr && nativeDisplay != gDisplay)
        {
            if (gLocalDisplay)
            {
                wl_display_disconnect(gDisplay);
            }
            fprintf(stderr, "WaylandWindow::WaylandWindow: Display reassignment\n");
        }
        gDisplay      = reinterpret_cast<wl_display *>(nativeDisplay);
        gLocalDisplay = false;
    }
    else if (!gDisplay)
    {
        gDisplay      = wl_display_connect(nullptr);
        gLocalDisplay = true;
    }
}

WaylandWindow::~WaylandWindow()
{
    destroy();

    if (mXdgWmBase)
    {
        xdg_wm_base_destroy(mXdgWmBase);
        mXdgWmBase = nullptr;
    }

    if (gLocalDisplay)
    {
        wl_display_flush(gDisplay);
        wl_display_disconnect(gDisplay);
    }
    gDisplay = nullptr;
}

void WaylandWindow::RegistryHandleGlobal(void *data,
                                         struct wl_registry *registry,
                                         uint32_t name,
                                         const char *interface,
                                         uint32_t version)
{
    WaylandWindow *vc = reinterpret_cast<WaylandWindow *>(data);

    if (strcmp(interface, xdg_wm_base_interface.name) == 0)
    {
        vc->mXdgWmBase = static_cast<xdg_wm_base *>(wl_registry_bind(
            registry, name, &xdg_wm_base_interface, std::min(static_cast<uint32_t>(3), version)));
        xdg_wm_base_add_listener(vc->mXdgWmBase, &xdg_wm_base_listener, data);
    }
    else if (strcmp(interface, wl_compositor_interface.name) == 0)
    {
        vc->mCompositor = static_cast<wl_compositor *>(wl_registry_bind(
            registry, name, &wl_compositor_interface, std::min(static_cast<uint32_t>(1), version)));
    }
}

void WaylandWindow::RegistryHandleGlobalRemove(void *data,
                                               struct wl_registry *registry,
                                               uint32_t name)
{}

const struct wl_registry_listener WaylandWindow::registryListener = {
    WaylandWindow::RegistryHandleGlobal, WaylandWindow::RegistryHandleGlobalRemove};

bool WaylandWindow::initializeImpl(const std::string &name, int width, int height)
{
    destroy();

    if (!gDisplay)
    {
        gDisplay      = wl_display_connect(nullptr);
        gLocalDisplay = true;
        if (!gDisplay)
        {
            return false;
        }
    }

    // Get registry of display
    struct wl_registry *registry = wl_display_get_registry(gDisplay);
    wl_registry_add_listener(registry, &registryListener, this);

    // Round-trip to get globals
    wl_display_roundtrip(gDisplay);
    if (!mCompositor)
    {
        return false;
    }

    // We don't need this anymore; we don't track output changes
    wl_registry_destroy(registry);

    mSurface = wl_compositor_create_surface(mCompositor);
    if (!mSurface)
    {
        return false;
    }

    {
        mXdgSurface = xdg_wm_base_get_xdg_surface(mXdgWmBase, mSurface);
        xdg_surface_add_listener(mXdgSurface, &xdg_surface_listener, this);

        mXdgToplevel = xdg_surface_get_toplevel(mXdgSurface);
        xdg_toplevel_add_listener(mXdgToplevel, &xdg_toplevel_listener, this);
        xdg_toplevel_set_app_id(mXdgToplevel, name.c_str());
        xdg_toplevel_set_title(mXdgToplevel, name.c_str());

        mWaitForConfigure = true;
        wl_surface_commit(mSurface);
        while (mWaitForConfigure)
        {
            if (wl_display_dispatch(gDisplay) < 0)
            {
                break;
            }
        }
    }

    mWindow = wl_egl_window_create(mSurface, width, height);
    if (!mWindow)
    {
        return false;
    }

    fds[0] = {wl_display_get_fd(gDisplay), POLLIN, 0};

    mY      = 0;
    mX      = 0;
    mWidth  = width;
    mHeight = height;

    return true;
}

void WaylandWindow::disableErrorMessageDialog() {}

void WaylandWindow::destroy()
{
    if (mWindow)
    {
        wl_egl_window_destroy(mWindow);
        mWindow = nullptr;
    }

    if (mSurface)
    {
        wl_surface_destroy(mSurface);
        mSurface = nullptr;
    }

    if (mCompositor)
    {
        wl_compositor_destroy(mCompositor);
        mCompositor = nullptr;
    }
}

void WaylandWindow::resetNativeWindow() {}

void WaylandWindow::setNativeDisplay(EGLNativeDisplayType display)
{
    if (gDisplay && gDisplay != display)
    {
        fprintf(stderr, "WaylandWindow::setNativeDisplay: Display already acquired\n");
        return;
    }
    gDisplay = reinterpret_cast<wl_display *>(display);
}

EGLNativeWindowType WaylandWindow::getNativeWindow() const
{
    return reinterpret_cast<EGLNativeWindowType>(mWindow);
}

void *WaylandWindow::getWaylandDisplay() const
{
    if (gDisplay == nullptr)
    {
        wl_display *display = wl_display_connect(nullptr);
        if (!display)
        {
            return nullptr;
        }
        gDisplay = display;
    }
    return static_cast<void *>(gDisplay);
}

EGLNativeDisplayType WaylandWindow::getNativeDisplay() const
{
    return reinterpret_cast<EGLNativeDisplayType>(gDisplay);
}

void WaylandWindow::messageLoop()
{
    while (wl_display_prepare_read(gDisplay) != 0)
        wl_display_dispatch_pending(gDisplay);
    if (wl_display_flush(gDisplay) < 0 && errno != EAGAIN)
    {
        wl_display_cancel_read(gDisplay);
        return;
    }
    if (poll(fds, 1, 0) > 0)
    {
        wl_display_read_events(gDisplay);
        wl_display_dispatch_pending(gDisplay);
    }
    else
    {
        wl_display_cancel_read(gDisplay);
    }
}

void WaylandWindow::setMousePosition(int x, int y) {}

bool WaylandWindow::setOrientation(int width, int height)
{
    return true;
}

bool WaylandWindow::setPosition(int x, int y)
{
    // sub-surfaces can be positioned relative to their parent
    return true;
}

bool WaylandWindow::resize(int width, int height)
{
    wl_egl_window_resize(mWindow, width, height, 0, 0);

    mWidth  = width;
    mHeight = height;

    return true;
}

void WaylandWindow::setVisible(bool isVisible) {}

void WaylandWindow::signalTestEvent()
{
    Event event{};
    event.Type = Event::EVENT_TEST;
    pushEvent(std::move(event));
}

void WaylandWindow::xdg_wm_base_ping(void * /* data */,
                                     struct xdg_wm_base *xdg_wm_base,
                                     uint32_t serial)
{
    xdg_wm_base_pong(xdg_wm_base, serial);
}

const struct xdg_wm_base_listener WaylandWindow::xdg_wm_base_listener = {
    .ping = xdg_wm_base_ping,
};

void WaylandWindow::handle_xdg_surface_configure(void *data,
                                                 struct xdg_surface *xdg_surface,
                                                 uint32_t serial)
{
    auto *w = static_cast<WaylandWindow *>(data);
    xdg_surface_ack_configure(xdg_surface, serial);
    w->mWaitForConfigure = false;
}

const struct xdg_surface_listener WaylandWindow::xdg_surface_listener = {
    .configure = handle_xdg_surface_configure};

void WaylandWindow::handle_toplevel_configure(void *data,
                                              struct xdg_toplevel * /* toplevel */,
                                              int32_t width,
                                              int32_t height,
                                              struct wl_array *states)
{
    auto *w = static_cast<WaylandWindow *>(data);

    w->mFullscreen = false;
    w->mMaximized  = false;
    w->mResize     = false;
    w->mActivated  = false;

    const uint32_t *state;
    WL_ARRAY_FOR_EACH(state, states, const uint32_t *)
    {
        switch (*state)
        {
            case XDG_TOPLEVEL_STATE_FULLSCREEN:
                w->mFullscreen = true;
                break;
            case XDG_TOPLEVEL_STATE_MAXIMIZED:
                w->mMaximized = true;
                break;
            case XDG_TOPLEVEL_STATE_RESIZING:
            {
                Event event{};
                event.Type = Event::EVENT_RESIZED;
                event.Size = {width, height};
                w->pushEvent(std::move(event));
                w->mResize = true;
                break;
            }
            case XDG_TOPLEVEL_STATE_ACTIVATED:
            {
                Event event{};
                event.Type = Event::EVENT_GAINED_FOCUS;
                w->pushEvent(std::move(event));
                w->mActivated = true;
                break;
            }
        }
    }

    if (width > 0 && height > 0)
    {
        if (!w->mFullscreen && !w->mMaximized)
        {
            w->mWindowSize.width  = width;
            w->mWindowSize.height = height;
        }
        w->mGeometry.width  = width;
        w->mGeometry.height = height;
    }
    else if (!w->mFullscreen && !w->mMaximized)
    {
        w->mGeometry.width  = w->mWindowSize.width;
        w->mGeometry.height = w->mWindowSize.height;
    }

    w->resize(w->mGeometry.width, w->mGeometry.height);
}

void WaylandWindow::handle_toplevel_close(void *data, struct xdg_toplevel * /* xdg_toplevel */)
{
    auto *w = static_cast<WaylandWindow *>(data);

    Event event{};
    event.Type = Event::EVENT_CLOSED;
    w->pushEvent(std::move(event));
}

const struct xdg_toplevel_listener WaylandWindow::xdg_toplevel_listener = {
    .configure        = handle_toplevel_configure,
    .close            = handle_toplevel_close,
    .configure_bounds = nullptr,
    .wm_capabilities  = nullptr,
};

bool IsWaylandWindowAvailable()
{
    if (!gDisplay)
    {
        wl_display *display = wl_display_connect(nullptr);
        if (!display)
        {
            return false;
        }
        wl_display_flush(display);
        wl_display_disconnect(display);
    }
    return true;
}
