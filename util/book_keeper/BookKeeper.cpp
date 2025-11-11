//
// Copyright 2025 The ANGLE Project Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.
//

// BookKeeper.cpp: Book keeper class to detect GL object leakages.

#include "BookKeeper.h"

#include <android/log.h>

#define LOG_TAG "BookKeeperAccounting"

#define ALOGI(msg, ...) __android_log_print(ANDROID_LOG_INFO, LOG_TAG, (msg), __VA_ARGS__)

namespace angle
{

void BookKeeper::LogGlGenEvent(uint64_t name, Type type)
{
    if (name == 0)
    {
        return;
    }
    {
        std::lock_guard<std::mutex> lock(mMutex);
        auto &storage = mGlObjects[static_cast<size_t>(type)];
        auto it       = storage.find(name);
        if (it != storage.end())
        {
            ALOGI("GL \"%s\" name (%zu) already exists, RefNameCount=(%zu=>%zu)", GetTypeName(type),
                  name, it->second.mRefNameCount, it->second.mRefNameCount + 1);
            it->second.IncRefNameCount();
        }
        else
        {
            ALOGI("GL \"%s\" name (%zu) is created", GetTypeName(type), name);
            storage.insert(std::make_pair(name, GlObject(name)));
        }
    }
}

void BookKeeper::LogGlBindEvent(uint64_t name, Type type)
{
    if (name == 0)
    {
        return;
    }
    {
        std::lock_guard<std::mutex> lock(mMutex);
        auto &storage = mGlObjects[static_cast<size_t>(type)];
        auto it       = storage.find(name);
        if (it == storage.end())
        {
            ALOGI("GL \"%s\" name (%zu) does not exist", GetTypeName(type), name);
            return;
        }
        else if (it->second.mRefBindCount > 0)
        {
            ALOGI("GL \"%s\" name (%zu) is already bound, previous binding is broken",
                  GetTypeName(type), name);
        }
        else
        {
            ALOGI("GL \"%s\" name (%zu) is bound", GetTypeName(type), name);
        }
        it->second.IncRefBindCount();
    }
}

void BookKeeper::LogGlDeleteEvent(uint64_t name, Type type)
{
    if (name == 0)
    {
        return;
    }
    {
        std::lock_guard<std::mutex> lock(mMutex);
        auto &storage = mGlObjects[static_cast<size_t>(type)];
        auto it       = storage.find(name);
        if (it == storage.end())
        {
            ALOGI("GL \"%s\" name (%zu) does not exist", GetTypeName(type), name);
            return;
        }
        else
        {
            if (it->second.mRefNameCount > 1 || it->second.mRefBindCount > 1)
            {
                if (it->second.mRefNameCount > 1)
                {
                    ALOGI("Deleting GL \"%s\" name (%zu), but RefNameCount=%zu > 1",
                          GetTypeName(type), name, it->second.mRefNameCount);
                }
                if (it->second.mRefBindCount > 1)
                {
                    ALOGI("Deleting GL \"%s\" name (%zu), but mRefBindCount=%zu > 1",
                          GetTypeName(type), name, it->second.mRefBindCount);
                }
            }
            else
            {
                ALOGI("GL \"%s\" name (%zu) is deleted", GetTypeName(type), name);
                storage.erase(it);
            }
        }
    }
}

void BookKeeper::PerformBookKeeping()
{
    std::lock_guard<std::mutex> lock(mMutex);
    for (size_t i = 0; i < mGlObjects.size(); ++i)
    {
        auto &storage = mGlObjects[i];
        if (storage.size() > 0)
        {
            ALOGI("(%s) Number of still-alive GL \"%s\" objects: %zu", mStoryName.c_str(),
                  GetTypeName(static_cast<Type>(i)), storage.size());
            for (auto it = storage.begin(); it != storage.end(); ++it)
            {
                if (it->second.mRefBindCount == 0)
                {
                    ALOGI(
                        "    Unused GL \"%s\" object name(%zu), RefNameCount=%zu, RefBindCount=%zu",
                        GetTypeName(static_cast<Type>(i)), it->first, it->second.mRefNameCount,
                        it->second.mRefBindCount);
                }
                else
                {
                    ALOGI(
                        "    Leaked GL \"%s\" object name(%zu), RefNameCount=%zu, RefBindCount=%zu",
                        GetTypeName(static_cast<Type>(i)), it->first, it->second.mRefNameCount,
                        it->second.mRefBindCount);
                }
                if (mTryDeletingLeakedObjects && it->second.mRefBindCount > 0)
                {
                    ALOGI("    Try deleting leaked GL \"%s\" object name (%zu)",
                          GetTypeName(static_cast<Type>(i)), it->first);
                    GLuint name = static_cast<GLuint>(it->first);
                    switch (static_cast<Type>(i))
                    {
                        case Type::BUFFER:
                            reinterpret_cast<PFNGLGENTRANSFORMFEEDBACKSPROC>(
                                GetGlFunctionEntry("glDeleteBuffers"))(1, &name);
                            break;
                        case Type::FRAMEBUFFER:
                            reinterpret_cast<PFNGLDELETEFRAMEBUFFERSPROC>(
                                GetGlFunctionEntry("glDeleteFramebuffers"))(1, &name);
                            break;
                        case Type::RENDERBUFFER:
                            reinterpret_cast<PFNGLDELETERENDERBUFFERSPROC>(
                                GetGlFunctionEntry("glDeleteRenderbuffers"))(1, &name);
                            break;
                        case Type::TEXTURE:
                            reinterpret_cast<PFNGLDELETETEXTURESPROC>(
                                GetGlFunctionEntry("glDeleteTextures"))(1, &name);
                            break;
                        case Type::QUERY:
                            reinterpret_cast<PFNGLDELETEQUERIESPROC>(
                                GetGlFunctionEntry("glDeleteQueries"))(1, &name);
                            break;
                        case Type::VERTEX_ARRAY:
                            reinterpret_cast<PFNGLDELETETEXTURESPROC>(
                                GetGlFunctionEntry("glDeleteRenderbuffers"))(1, &name);
                            break;
                        case Type::SAMPLER:
                            reinterpret_cast<PFNGLDELETEVERTEXARRAYSPROC>(
                                GetGlFunctionEntry("glDeleteVertexArrays"))(1, &name);
                            break;
                        case Type::TRANSFORM_FEEDBACK:
                            reinterpret_cast<PFNGLDELETETRANSFORMFEEDBACKSPROC>(
                                GetGlFunctionEntry("glDeleteTransformFeedbacks"))(1, &name);
                            break;
                        case Type::PROGRAM:
                            reinterpret_cast<PFNGLDELETEPROGRAMPROC>(
                                GetGlFunctionEntry("glDeleteProgram"))(name);
                            break;
                        case Type::SHADER:
                            reinterpret_cast<PFNGLDELETESHADERPROC>(
                                GetGlFunctionEntry("glDeleteShader"))(name);
                            break;
                        case Type::SYNC:
#if 0
                            glDeleteSync(name);
#endif
                            break;
                        default:
                            break;
                    }
                }
            }
        }
    }
    Reset();
}

std::string *BookKeeper::GetStoryNamePointer()
{
    return &mStoryName;
}

void BookKeeper::Reset()
{
    for (size_t i = 0; i < mGlObjects.size(); ++i)
    {
        mGlObjects[i].clear();
    }
}

EGLFuncPointer BookKeeper::GetGlFunctionEntry(const char *name)
{
    return mGlFunctionMap[name];
}

void BookKeeper::SetGlFunctionEntry(const char *name, EGLFuncPointer address)
{
    mGlFunctionMap[name] = address;
}

BookKeeper::BookKeeper() : mTryDeletingLeakedObjects(false)
{
    mGlObjects.resize(static_cast<size_t>(Type::MAX_ENUM));
    Reset();
}

}  // namespace angle
