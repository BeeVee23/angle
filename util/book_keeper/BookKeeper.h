//
// Copyright 2025 The ANGLE Project Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.
//

// BookKeeper.h: Book keeper class to detect GL object leakages.

#ifndef UTIL_BOOK_KEEPER_BOOK_KEEPER_H_
#define UTIL_BOOK_KEEPER_BOOK_KEEPER_H_

#include <cstdint>
#include <limits>
#include <mutex>
#include <string>
#include <unordered_map>
#include <vector>

#include <EGL/egl.h>
#include <GLES3/gl3.h>

typedef __eglMustCastToProperFunctionPointerType EGLFuncPointer;
typedef void *(*PFNEGLGETNEXTLAYERPROCADDRESSPROC)(void *, const char *);

namespace angle
{

class BookKeeper
{
  public:
    enum class Type : uint8_t
    {
        BUFFER             = 0,
        FRAMEBUFFER        = 1,
        RENDERBUFFER       = 2,
        TEXTURE            = 3,
        QUERY              = 4,
        VERTEX_ARRAY       = 5,
        SAMPLER            = 6,
        TRANSFORM_FEEDBACK = 7,
        PROGRAM            = 8,
        SHADER             = 9,
        SYNC               = 10,

        MAX_ENUM,
    };

    const char *GetTypeName(Type type)
    {
        switch (type)
        {
            case Type::BUFFER:
                return "Buffer";
            case Type::FRAMEBUFFER:
                return "Framebuffer";
            case Type::RENDERBUFFER:
                return "Renderbuffer";
            case Type::TEXTURE:
                return "Texture";
            case Type::QUERY:
                return "Query";
            case Type::VERTEX_ARRAY:
                return "VertexArray";
            case Type::SAMPLER:
                return "Sampler";
            case Type::TRANSFORM_FEEDBACK:
                return "TransformFeedback";
            case Type::PROGRAM:
                return "Program";
            case Type::SHADER:
                return "Shader";
            case Type::SYNC:
                return "Sync";
            default:
                break;
        }
        return "Unknown";
    }

    struct GlObject
    {
        GlObject(uint64_t name) : mName(name), mRefNameCount(1), mRefBindCount(0) {}

        void IncRefNameCount()
        {
            if (mRefNameCount == std::numeric_limits<uint64_t>::max())
            {
                return;
            }
            ++mRefNameCount;
        }

        void IncRefBindCount()
        {
            if (mRefBindCount == std::numeric_limits<uint64_t>::max())
            {
                return;
            }
            ++mRefBindCount;
        }

        uint64_t mName;
        uint64_t mRefNameCount;
        uint64_t mRefBindCount;
    };

  public:
    BookKeeper();
    virtual ~BookKeeper() {}

    void LogGlGenEvent(uint64_t name, Type type);
    void LogGlBindEvent(uint64_t name, Type type);
    void LogGlDeleteEvent(uint64_t name, Type type);

    void PerformBookKeeping();
    std::string *GetStoryNamePointer();

    EGLFuncPointer GetGlFunctionEntry(const char *name);
    void SetGlFunctionEntry(const char *name, EGLFuncPointer address);

    void Reset();

  private:
    std::unordered_map<std::string, EGLFuncPointer> mGlFunctionMap;
    std::vector<std::unordered_map<uint64_t, GlObject>> mGlObjects;
    std::string mStoryName;
    std::mutex mMutex;
    bool mTryDeletingLeakedObjects;
};

}  // namespace angle

#endif  // UTIL_BOOK_KEEPER_BOOK_KEEPER_H_
