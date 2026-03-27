//
// Copyright 2002 The ANGLE Project Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.
//

// HandleAllocator.h: Defines the gl::HandleAllocator class, which is used to
// allocate GL handles.

#ifndef LIBANGLE_HANDLEALLOCATOR_H_
#define LIBANGLE_HANDLEALLOCATOR_H_

#include "common/angleutils.h"

#include "angle_gl.h"

namespace gl
{

class HandleAllocator final : angle::NonCopyable
{
  public:
    // Allocation strategy for handle allocation
    enum class AllocationStrategy
    {
        PreferUnallocated,  // Prefer never-allocated handles over released handles.
        PreferReleased,     // Prefer released handles over unallocated handles. Reuse first
    };

    explicit HandleAllocator(GLuint maximumHandleValue);
    // Specify maximum handle value and allocation strategy. Used for testing.
    HandleAllocator(GLuint maximumHandleValue, AllocationStrategy strategy);

    ~HandleAllocator();

    bool allocate(GLuint *outId);
    bool allocate(GLuint *outId, AllocationStrategy strategy);
    void release(GLuint handle);
    void reserve(GLuint handle);
    void reset();
    bool anyHandleAvailableForAllocation() const;

    void enableLogging(bool enabled);

    void setAllocationStrategy(AllocationStrategy strategy);

  private:
    const GLuint mMaxValue;
    AllocationStrategy mAllocationStrategy;

    // Represents an inclusive range [begin, end]
    struct HandleRange
    {
        HandleRange(GLuint beginIn, GLuint endIn) : begin(beginIn), end(endIn) {}

        GLuint begin;
        GLuint end;
    };

    struct HandleRangeComparator;

    // The freelist consists of never-allocated handles, stored
    // as ranges, and handles that were previously allocated and
    // released, stored in a heap.
    std::vector<HandleRange> mUnallocatedList;
    std::vector<GLuint> mReleasedList;

    bool mLoggingEnabled;
};

}  // namespace gl

#endif  // LIBANGLE_HANDLEALLOCATOR_H_
