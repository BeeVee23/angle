//
// Copyright 2016 The ANGLE Project Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.
//
// Observer_unittest:
//   Unit tests for Observers and related classes.

#include <gtest/gtest.h>

#include <atomic>
#include <thread>

#include "libANGLE/Observer.h"

using namespace angle;
using namespace testing;

namespace
{

struct ObserverClass : public ObserverInterface
{
    void onSubjectStateChange(SubjectIndex index, SubjectMessage message) override
    {
        wasNotified = true;
    }
    bool wasNotified = false;
};

// Test that Observer/Subject state change notifications work.
TEST(ObserverTest, BasicUsage)
{
    Subject subject;
    ObserverClass observer;
    ObserverBinding binding(&observer, 0u);

    binding.bind(&subject);
    ASSERT_FALSE(observer.wasNotified);
    subject.onStateChange(SubjectMessage::SubjectChanged);
    ASSERT_TRUE(observer.wasNotified);
}

// ---------------------------------------------------------------------------
// POC: Cross-thread UAF in Subject::onStateChange.
//
// Demonstrates that Subject::mObservers (FastVector<ObserverBindingBase*, 8>,
// Observer.h:168) has NO synchronisation: addObserver/removeObserver
// (Observer.h:154-163) mutate it without a lock, and onStateChange
// (Observer.cpp:40-49) iterates it without a lock.
//
// In Chrome on Android with DrDc, this race is reached via
// Image::notifySiblings (Image.cpp:633) -> Texture::onSubjectStateChange ->
// Subject::onStateChange on the DrDc thread, while the GPU-main thread
// destroys a Framebuffer whose ObserverBinding is registered on the same
// source Texture S. The ContextMutex that would serialise these accesses is
// disabled in Chrome builds (BUILD.gn:72-73, angle_enable_share_context_lock =
// !build_with_chromium).
//
// This test models that exact interleaving: Thread A iterates a Subject's
// observers (the DrDc role), Thread B unbinds + frees an observer on that
// same Subject (the GPU-main Framebuffer-destruction role). ASAN catches the
// resulting heap-use-after-free on the ObserverBindingBase / ObserverInterface
// virtual call.
// ---------------------------------------------------------------------------

// A "slow" observer whose callback widens the race window: while Thread A is
// busy inside this observer's onSubjectStateChange, Thread B has time to
// remove+free a sibling observer that Thread A is about to dereference.
struct SlowObserver : public ObserverInterface
{
    void onSubjectStateChange(SubjectIndex index, SubjectMessage message) override
    {
        // Spin briefly. In the real attack the equivalent delay comes from
        // Framebuffer::onSubjectStateChange touching cache state.
        volatile int spin = 0;
        while (spin < 50)
        {
            spin = spin + 1;
        }
    }
};

// Heap-allocated stand-in for the gl::Framebuffer that observes the source
// Texture in the real attack. It has a vtable (ObserverInterface is virtual),
// so a UAF on it gives a virtual-call-through-freed-vtable primitive.
struct VictimObserver : public ObserverInterface
{
    void onSubjectStateChange(SubjectIndex index, SubjectMessage message) override
    {
        // Touch a member to force a load through `this` after the vtable read.
        sink = sink + 1;
    }
    volatile int sink = 0;
};

// Verify that concurrent iteration and removal does not crash.
TEST(ObserverTest, ConcurrentIterationAndRemoval_CrossThreadUAF)
{
    // The Subject here plays the role of the source Texture S retained in
    // EGLImageBacking::source_texture_holders_ on Android.
    Subject subject;

    // Pre-populate the observer list with a few long-lived "slow" observers.
    // These pad out the FastVector inline storage so that iteration in
    // Subject::onStateChange spends measurable time inside the loop body --
    // the longer Thread A spends iterating, the wider the window for Thread B
    // to land removeObserver+free between Thread A's pointer-load and its
    // dereference.
    constexpr int kPadObservers = 4;
    std::array<SlowObserver, kPadObservers> padObservers;
    std::array<ObserverBinding, kPadObservers> padBindings;
    for (int i = 0; i < kPadObservers; ++i)
    {
        padBindings[i] = ObserverBinding(&padObservers[i], static_cast<SubjectIndex>(i));
        padBindings[i].bind(&subject);
    }

    std::atomic<bool> stop{false};

    // ---- Thread A: the "DrDc thread" ----
    // Tight loop on Subject::onStateChange, which executes:
    //   for (const ObserverBindingBase *binding : mObservers)
    //       binding->getObserver()->onSubjectStateChange(...)
    // with NO lock held (Observer.cpp:45-48).
    std::thread iteratorThread([&]() {
        while (!stop.load(std::memory_order_relaxed))
        {
            subject.onStateChange(SubjectMessage::ContentsChanged);
        }
    });

    // ---- Thread B: the "GPU-main thread" ----
    // Repeatedly create a heap-allocated observer + binding, attach it to the
    // Subject (addObserver -> push_back), then destroy it. The destroy path
    // is ~ObserverBinding -> reset() -> bind(nullptr) ->
    // mSubject->removeObserver(this) -> FastVector::remove_and_permute, then
    // the heap memory backing the ObserverBinding and ObserverInterface is
    // freed. If Thread A loaded the ObserverBindingBase* from mObservers[k]
    // before remove_and_permute ran, its subsequent
    //   binding->getObserver()->onSubjectStateChange(...)
    // dereferences freed memory.
    constexpr int kIterations = 200000;
    for (int i = 0; i < kIterations; ++i)
    {
        VictimObserver *victim   = new VictimObserver();
        ObserverBinding *binding = new ObserverBinding(victim, 99u);

        binding->bind(&subject);  // addObserver: mObservers.push_back(binding)

        // Race window opens here: Thread A may be mid-iteration with a copy
        // of `binding` in a register.

        delete binding;  // ~ObserverBinding -> removeObserver ->
                         // remove_and_permute, then free(binding)
        delete victim;   // free the ObserverInterface (vtable owner)
    }

    stop.store(true, std::memory_order_relaxed);
    iteratorThread.join();
}

}  // anonymous namespace
