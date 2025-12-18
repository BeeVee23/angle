//
// Copyright 2025 The ANGLE Project Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.
//

// BlobCacheImpl.h: Implementation methods of BlobCache

#ifndef LIBANGLE_RENDERER_BLOBCACHEIMPL_H_
#define LIBANGLE_RENDERER_BLOBCACHEIMPL_H_

#include "common/angleutils.h"

namespace rx
{

class BlobCacheImpl : angle::NonCopyable
{
  public:
    BlobCacheImpl() {}
    virtual ~BlobCacheImpl() {}

    virtual void destroy() {}
};

}  // namespace rx

#endif  // LIBANGLE_RENDERER_BLOBCACHEIMPL_H_
