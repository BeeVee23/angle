//
// Copyright 2022 The ANGLE Project Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.
//

// WaylandWindow.h: Definition of the implementation of OSWindow for Wayland

#ifndef UTIL_WAYLAND_WINDOW_H
#define UTIL_WAYLAND_WINDOW_H

#include <poll.h>
#include <wayland-client.h>
#include <wayland-egl-core.h>

#include "xdg-shell-client-protocol.h"

#include "util/OSWindow.h"
#include "util/util_export.h"

bool IsWaylandWindowAvailable();

class ANGLE_UTIL_EXPORT WaylandWindow : public OSWindow
{
  public:
    WaylandWindow(void *nativeDisplay = nullptr);
    ~WaylandWindow() override;

    void disableErrorMessageDialog() override;
    void destroy() override;

    void resetNativeWindow() override;
    EGLNativeWindowType getNativeWindow() const override;

    void setNativeDisplay(EGLNativeDisplayType display) override;
    EGLNativeDisplayType getNativeDisplay() const override;

    void *getWaylandDisplay() const;

    void messageLoop() override;

    void setMousePosition(int x, int y) override;
    bool setOrientation(int width, int height) override;
    bool setPosition(int x, int y) override;
    bool resize(int width, int height) override;
    void setVisible(bool isVisible) override;

    void signalTestEvent() override;

  private:
    struct wl_compositor *mCompositor;
    struct wl_surface *mSurface;
    struct wl_egl_window *mWindow;
    std::string mAppId;

    struct xdg_wm_base *mXdgWmBase;
    struct xdg_surface *mXdgSurface;
    struct xdg_toplevel *mXdgToplevel;

    struct
    {
        int32_t width;
        int32_t height;
    } mGeometry;

    struct
    {
        int32_t width;
        int32_t height;
    } mWindowSize{};

    bool mWaitForConfigure = false;

    bool mFullscreen = false;
    bool mMaximized  = false;
    bool mResize     = false;
    bool mActivated  = false;

    struct pollfd fds[1];

    static void RegistryHandleGlobal(void *data,
                                     struct wl_registry *registry,
                                     uint32_t name,
                                     const char *interface,
                                     uint32_t version);
    static void RegistryHandleGlobalRemove(void *data, struct wl_registry *registry, uint32_t name);

    bool initializeImpl(const std::string &name, int width, int height) override;

    static const struct wl_registry_listener registryListener;

    static void xdg_wm_base_ping(void *data, struct xdg_wm_base *xdg_wm_base, uint32_t serial);

    static const struct xdg_wm_base_listener xdg_wm_base_listener;

    static void handle_xdg_surface_configure(void *data,
                                             struct xdg_surface *xdg_surface,
                                             uint32_t serial);

    static const struct xdg_surface_listener xdg_surface_listener;

    static void handle_toplevel_configure(void *data,
                                          struct xdg_toplevel *toplevel,
                                          int32_t width,
                                          int32_t height,
                                          struct wl_array *states);

    static void handle_toplevel_close(void *data, struct xdg_toplevel *xdg_toplevel);

    static const struct xdg_toplevel_listener xdg_toplevel_listener;
};

#endif  // UTIL_WAYLAND_WINDOW_H
