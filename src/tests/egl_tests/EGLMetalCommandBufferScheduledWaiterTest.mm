//
// Copyright 2025 The ANGLE Project Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.
//
// EGLMetalCommandBufferScheduledWaiterTest.mm:
//   Checks the implementation of EGL_ANGLE_metal_command_buffer_scheduled_waiter.
//

#include <Block.h>
#include <gtest/gtest.h>
#include <thread>
#include <tuple>

#include "common/debug.h"
#include "common/string_utils.h"
#include "gpu_info_util/SystemInfo.h"
#include "test_utils/ANGLETest.h"
#include "test_utils/angle_test_platform.h"
#include "test_utils/system_info_util.h"
#include "util/OSWindow.h"

using namespace angle;

class EGLMetalCommandBufferScheduledWaiterTest : public ANGLETest<>
{
  public:
    void testSetUp() override
    {
        ANGLE_SKIP_TEST_IF(!IsEGLDisplayExtensionEnabled(
            getDisplay(), "EGL_ANGLE_metal_command_buffer_scheduled_waiter"));
    }

  protected:
    EGLDisplay getDisplay() const { return getEGLWindow()->getDisplay(); }
    EGLContext getContext() const { return getEGLWindow()->getContext(); }
};

// Test eglGetMetalCommandBufferScheduledWaiterANGLE call without any crash.
TEST_P(EGLMetalCommandBufferScheduledWaiterTest, GetMetalCommandBufferScheduledWaiter)
{
    glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT);
    glFinish();

    void (^waiter)() = (__bridge void (^)())eglGetMetalCommandBufferScheduledWaiterANGLE(
        getDisplay(), getContext());
    ASSERT_NE(waiter, nullptr);
    waiter();
    Block_release(waiter);
}

// Test eglGetMetalCommandBufferScheduledWaiterANGLE can be called on another thread.
TEST_P(EGLMetalCommandBufferScheduledWaiterTest, GetMetalCommandBufferScheduledWaiterThreadSafe)
{
    glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT);
    glFinish();

    void (^waiter)() = (__bridge void (^)())eglGetMetalCommandBufferScheduledWaiterANGLE(
        getDisplay(), getContext());
    ASSERT_NE(waiter, nullptr);

    std::thread thread([waiter]() { waiter(); });
    thread.join();
    Block_release(waiter);
}

// Test eglGetMetalCommandBufferScheduledWaiterANGLE can be called after the work is done.
TEST_P(EGLMetalCommandBufferScheduledWaiterTest, GetMetalCommandBufferScheduledWaiterAfterWorkDone)
{
    glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT);
    glFinish();

    void (^waiter)() = (__bridge void (^)())eglGetMetalCommandBufferScheduledWaiterANGLE(
        getDisplay(), getContext());
    ASSERT_NE(waiter, nullptr);

    std::thread thread([waiter]() { waiter(); });
    thread.join();
    Block_release(waiter);
}

// Test eglGetMetalCommandBufferScheduledWaiterANGLE implicitly submits pending commands.
TEST_P(EGLMetalCommandBufferScheduledWaiterTest, GetMetalCommandBufferScheduledWaiterImplicitSubmit)
{
    glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT);

    void (^waiter)() = (__bridge void (^)())eglGetMetalCommandBufferScheduledWaiterANGLE(
        getDisplay(), getContext());
    ASSERT_NE(waiter, nullptr);

    std::thread thread([waiter]() { waiter(); });
    thread.join();
    Block_release(waiter);
}

// Test eglGetMetalCommandBufferScheduledWaiterANGLE implicitly submits and can be called after the
// work is done.
TEST_P(EGLMetalCommandBufferScheduledWaiterTest,
       GetMetalCommandBufferScheduledWaiterImplicitSubmitAfterWorkDone)
{
    glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT);

    void (^waiter)() = (__bridge void (^)())eglGetMetalCommandBufferScheduledWaiterANGLE(
        getDisplay(), getContext());
    ASSERT_NE(waiter, nullptr);

    glFinish();

    std::thread thread([waiter]() { waiter(); });
    thread.join();
    Block_release(waiter);
}

ANGLE_INSTANTIATE_TEST(EGLMetalCommandBufferScheduledWaiterTest, ES2_METAL(), ES3_METAL());