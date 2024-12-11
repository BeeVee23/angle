//
// Copyright 2015 The ANGLE Project Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.
//

// ContextChild.h: Defines a base class for every resource wanting to know the context that creates
// it.

#ifndef LIBANGLE_CONTEXT_CHILD_H_
#define LIBANGLE_CONTEXT_CHILD_H_

#include "common/PackedEnums.h"

namespace gl
{
class ContextChild
{
  public:
    explicit ContextChild(ContextID creatorId) : mCreatorContextId(creatorId) {}

    ContextID getCreatorId() const { return mCreatorContextId; }

  private:
    const ContextID mCreatorContextId;
};
}  // namespace gl

#endif  // LIBANGLE_CONTEXT_CHILD_H_
