//
// Copyright 2013 The ANGLE Project Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.
//

// IndexRangeCache.h: Defines the gl::IndexRangeCache class which stores information about
// ranges of indices.

#ifndef LIBANGLE_INDEXRANGECACHE_H_
#define LIBANGLE_INDEXRANGECACHE_H_

#include "angle_gl.h"
#include "common/PackedEnums.h"
#include "common/angleutils.h"
#include "common/mathutil.h"

#include <map>

namespace gl
{
struct IndexRangeKey
{
    IndexRangeKey() = default;
    IndexRangeKey(DrawElementsType type, size_t offset, size_t count, bool primitiveRestart);
    bool operator<(const IndexRangeKey &rhs) const;
    bool operator==(const IndexRangeKey &rhs) const;

    DrawElementsType type{DrawElementsType::InvalidEnum};
    size_t offset{0};
    size_t count{0};
    bool primitiveRestartEnabled{false};
};

class IndexRangeCache
{
  public:
    IndexRangeCache();
    ~IndexRangeCache();

    void addRange(IndexRangeKey key, const IndexRange &range);
    bool findRange(IndexRangeKey key, IndexRange *outRange) const;

    void invalidateRange(size_t offset, size_t size);
    void clear();

  private:
    typedef std::map<IndexRangeKey, IndexRange> IndexRangeMap;
    IndexRangeMap mIndexRangeCache;
};

class InlineIndexRangeCache
{
  public:
    InlineIndexRangeCache() = default;
    InlineIndexRangeCache(IndexRangeKey key, const IndexRange &indexRange)
        : mPayload(indexRange), mKey(std::move(key))
    {}

    bool get(const IndexRangeKey &key, IndexRange *indexRangeOut)
    {
        if (mKey == key)
        {
            *indexRangeOut = mPayload;
            return true;
        }
        return false;
    }

  private:
    IndexRange mPayload{IndexRange::Undefined{}};
    IndexRangeKey mKey;
};

inline IndexRangeKey::IndexRangeKey(DrawElementsType type_,
                                    size_t offset_,
                                    size_t count_,
                                    bool primitiveRestartEnabled_)
    : type(type_), offset(offset_), count(count_), primitiveRestartEnabled(primitiveRestartEnabled_)
{}

inline bool IndexRangeKey::operator==(const IndexRangeKey &rhs) const
{
    return type == rhs.type && offset == rhs.offset && count == rhs.count &&
           primitiveRestartEnabled == rhs.primitiveRestartEnabled;
}

}  // namespace gl

#endif  // LIBANGLE_INDEXRANGECACHE_H_
