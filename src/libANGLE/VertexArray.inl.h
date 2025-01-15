//
// Copyright 2013 The ANGLE Project Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.
//
//
// VertexArray.inl.h: Implementations of inline functions of VertexArray
//

#ifndef LIBANGLE_VERTEXARRAY_INL_H_
#define LIBANGLE_VERTEXARRAY_INL_H_

#include "common/utilities.h"
#include "libANGLE/Context.h"

namespace gl
{

ANGLE_INLINE angle::Result VertexArray::getIndexRange(const Context *context,
                                                      DrawElementsType type,
                                                      GLsizei indexCount,
                                                      const void *indices,
                                                      IndexRange *indexRangeOut) const
{
    Buffer *elementArrayBuffer   = mState.mElementArrayBuffer.get();
    bool primitiveRestartEnabled = context->getState().isPrimitiveRestartEnabled();
    if (!elementArrayBuffer)
    {
        *indexRangeOut = ComputeIndexRange(type, indices, indexCount, primitiveRestartEnabled);
        return angle::Result::Continue;
    }
    IndexRangeKey key{type, static_cast<size_t>(reinterpret_cast<intptr_t>(indices)),
                      static_cast<size_t>(indexCount), primitiveRestartEnabled};
    if (mInlineIndexRangeCache.get(key, indexRangeOut))
    {
        return angle::Result::Continue;
    }
    ANGLE_TRY(elementArrayBuffer->getIndexRange(context, key, indexRangeOut));
    mInlineIndexRangeCache = InlineIndexRangeCache{std::move(key), *indexRangeOut};
    return angle::Result::Continue;
}

}  // namespace gl

#endif
