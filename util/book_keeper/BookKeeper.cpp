//
// Copyright 2025 The ANGLE Project Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.
//

// BookKeeper.cpp: Book keeper class to detect GL object leakages.

#include "BookKeeper.h"

#include <android/log.h>
#include <fcntl.h>
#include <stdlib.h>
#include <string.h>
#include <sys/types.h>
#include <unistd.h>
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <functional>
#include <iostream>
#include <vector>

#define LOG_TAG "GLESObjectBookKeeper"

#define ALOGI(msg, ...) __android_log_print(ANDROID_LOG_INFO, LOG_TAG, (msg), __VA_ARGS__)

namespace angle
{

BookKeeper::BookKeeper()
{
    ALOGI("%s", "BookKeeper::BookKeeper() called");
    mApisOfInterest = {
        // Shader keywords
        "glCompileShader",
        "glDeleteShader",
        "glCreateShader",
#if 0
        "glGetShaderiv",
        "glShaderSource",
        "glAttachShader",
        "glDetachShader",

        // Buffer keywords
        "eglPrepareSwapBuffersANGLE",
        "eglSwapBuffers",
        "glBindBuffer",
        "glBindBufferBase",
        "glBufferData",
        "glBufferSubData",
        "glDrawBuffers",
        "glFlushMappedBufferRange",
        "glGenBuffers",
        "glMapBufferRange",
        "glUnmapBuffer",
        "glDeleteBuffers",

        // Texture keywords
        "glActiveTexture",
        "glBindTexture",
        "glDeleteTextures",
        "glGenTextures",

        // VertexArrays keywords
        "glDeleteVertexArrays",
        "glGenVertexArrays",

        // Framebuffer keywords
        "glBindFramebuffer",
        "glDeleteFramebuffers",
        "glFramebufferRenderbuffer",
        "glFramebufferTexture2D",
        "glGenFramebuffers",
        "glInvalidateFramebuffer",

        // Renderbuffer keywords
        "glBindRenderbuffer",
        "glDeleteRenderbuffers",
        "glGenRenderbuffers",
        "glRenderbufferStorage",

        // Program keywords
        "glLinkProgram",
        "glCreateProgram",
        "glDeleteProgram",
        "glGetProgramInterfaceiv",
        "glGetProgramiv",
        "glUseProgram",

        // Context keywords
        "eglCreateContext",
        "eglDestroyContext",
#endif
    };

    mCancellationPairs = {
        {"glCompileShader", "glDeleteShader"},
        {"glCreateProgram", "glDeleteProgram"},
        {"glGenRenderbuffers", "glDeleteRenderbuffers"},
        {"glGenTextures", "glDeleteTextures"},
        {"glGenBuffers", "glDeleteBuffers"},
    };

    for (auto &api : mApisOfInterest)
    {
        mApiCounts[api] = 0;
    }
}

void BookKeeper::Reset()
{
    ALOGI("%s", "BookKeeper::Reset() called");
    mGlLogs.clear();
    for (auto &api : mApisOfInterest)
    {
        mApiCounts[api] = 0;
    }
}

void BookKeeper::Append(const std::string &msg)
{
    ALOGI("BookKeeper::Append(%s) called", msg.c_str());
#if 0
    std::string apiName = ExtractGlApiName(msg);
    auto it             = mApiCounts.find(apiName);
    if (it == mApiCounts.end())
    {
        return;
    }
    auto now         = std::chrono::system_clock::now();
    auto duration    = now.time_since_epoch();
    auto nanoseconds = std::chrono::duration_cast<std::chrono::nanoseconds>(duration);
    std::string args = ExtractArguments(msg);
    {
        std::unique_lock<std::mutex> lock(mMutex);
        mApiCounts[apiName]++;
        mGlLogs.push_back(GlLog(std::move(apiName), std::move(args), nanoseconds.count()));
    }
#endif
}

#if 0
static bool sortByValue(const std::pair<std::string, uint64_t> &a,
                        const std::pair<std::string, uint64_t> &b)
{
    return a.second > b.second;
}
#endif

void BookKeeper::BookKeep(const std::string &story)
{
    ALOGI("%s", "BookKeeper::BookKeep() called");
#if 0
    std::cout << "BookKeep(" << story << "): Number of logs: " << mGlLogs.size() << std::endl;

    // Look into logs to find out any leaks.
    for (auto &pair : mCancellationPairs)
    {
        size_t index = 0;
        std::vector<size_t> allocationIndices;
        std::vector<size_t> deallocationIndices;
        // Walk over the logs and record the indices of OpenGL APIs of interest.
        for (auto &glLog : mGlLogs)
        {
            if (pair.first == glLog.mApiName)
            {
                allocationIndices.push_back(index);
            }
            else if (pair.second == glLog.mApiName)
            {
                deallocationIndices.push_back(index);
            }
            index++;
        }
        // If it's imbalance, potentially leaks.
        if (allocationIndices.size() != deallocationIndices.size())
        {
            std::cout << "****Detected (" << story << ") imbalance API call counts between "
                      << pair.first << "(" << allocationIndices.size() << ") and " << pair.second
                      << "(" << deallocationIndices.size() << ")****" << std::endl;
        }
        std::vector<size_t> allocationHashes;
        for (auto allocIndex : allocationIndices)
        {
            size_t hash = std::hash<std::string>{}(mGlLogs[allocIndex].mArguments);
            allocationHashes.push_back(hash);
        }
        std::vector<size_t> deallocationHashes;
        for (auto deallocIndex : deallocationIndices)
        {
            size_t hash = std::hash<std::string>{}(mGlLogs[deallocIndex].mArguments);
            deallocationHashes.push_back(hash);
        }
        // Sweep and mark the alloc/dealloc arrays backward to find leaks, if any.
        // The arrays are sorted by timestamps.
        size_t sequencer = 0;
        for (int x = static_cast<int>(allocationHashes.size()) - 1; x >= 0; --x)
        {
            for (int y = static_cast<int>(deallocationHashes.size()) - 1; y >= 0; --y)
            {
                if (mGlLogs[deallocationIndices[y]].mTimestamp <
                    mGlLogs[allocationIndices[x]].mTimestamp)
                {
                    // Ensure a deallocation happened after an allocation.
                    break;
                }
                if (allocationHashes[x] > sequencer && deallocationHashes[y] > sequencer &&
                    allocationHashes[x] == deallocationHashes[y])
                {
                    // Hash integers are typically larger than a sequence number (starts from 0).
                    // If it's equal or less than the sequencer, means it's been marked.
                    allocationHashes[x]   = sequencer;
                    deallocationHashes[y] = sequencer;
                    sequencer++;
                    break;
                }
            }
        }
        if (sequencer < allocationHashes.size() || sequencer < deallocationHashes.size())
        {
            std::cout << "(" << story << ") List of all allocations(" << allocationIndices.size()
                      << "):" << std::endl;
            index = 0;
            for (auto allocIndex : allocationIndices)
            {
                size_t hash = std::hash<std::string>{}(mGlLogs[allocIndex].mArguments);
                std::cout << "    (" << mGlLogs[allocIndex].mTimestamp << ") "
                          << mGlLogs[allocIndex].mApiName << "(" << mGlLogs[allocIndex].mArguments
                          << "), hash=" << hash << ", index=" << index << std::endl;
                index++;
            }
            std::cout << "(" << story << ") List of de-allocations(" << deallocationIndices.size()
                      << "):" << std::endl;
            index = 0;
            for (auto deallocIndex : deallocationIndices)
            {
                size_t hash = std::hash<std::string>{}(mGlLogs[deallocIndex].mArguments);
                std::cout << "    (" << mGlLogs[deallocIndex].mTimestamp << ") "
                          << mGlLogs[deallocIndex].mApiName << "("
                          << mGlLogs[deallocIndex].mArguments << "), hash=" << hash
                          << ", index=" << index << std::endl;
                index++;
            }
        }
        if (sequencer < allocationHashes.size())
        {
            std::cout << "(" << story << ") List of **orphan** allocations("
                      << (allocationHashes.size() - sequencer) << "):" << std::endl;
            for (size_t i = 0; i < allocationHashes.size(); ++i)
            {
                if (allocationHashes[i] < sequencer)
                {
                    continue;
                }
                std::cout << "    (" << mGlLogs[allocationIndices[i]].mTimestamp << ") "
                          << mGlLogs[allocationIndices[i]].mApiName << "("
                          << mGlLogs[allocationIndices[i]].mArguments << "), index=" << i
                          << std::endl;
            }
        }
        if (sequencer < deallocationHashes.size())
        {
            std::cout << "(" << story << ") List of **orphan** de-allocations("
                      << (deallocationHashes.size() - sequencer) << "):" << std::endl;
            for (size_t i = 0; i < deallocationHashes.size(); ++i)
            {
                if (deallocationHashes[i] < sequencer)
                {
                    continue;
                }
                std::cout << "    (" << mGlLogs[deallocationIndices[i]].mTimestamp << ") "
                          << mGlLogs[deallocationIndices[i]].mApiName << "("
                          << mGlLogs[deallocationIndices[i]].mArguments << "), index=" << i
                          << std::endl;
            }
        }
    }

    std::cout << std::endl << "(" << story << ") Summary of GL call counts:" << std::endl;

    // Sort the list in descending order.
    std::vector<std::pair<std::string, uint64_t>> sortedGlCallCounts;
    for (auto &api : mApisOfInterest)
    {
        sortedGlCallCounts.push_back(std::pair<std::string, uint64_t>(api, mApiCounts[api]));
    }
    std::sort(sortedGlCallCounts.begin(), sortedGlCallCounts.end(), sortByValue);

    // Display the API counts.
    for (auto &sortedGlCallCount : sortedGlCallCounts)
    {
        auto it = mCancellationPairs.find(sortedGlCallCount.first);
        if (it != mCancellationPairs.end())
        {
            int64_t creationCount = mApiCounts[it->first];
            int64_t deletionCount = mApiCounts[it->second];
            int64_t balance       = deletionCount - creationCount;
            std::cout << sortedGlCallCount.first << ": " << sortedGlCallCount.second
                      << " (balance: " << balance;
            if (balance < 0)
            {
                std::cout << " **WATCH OUT MAY BE A LEAK** ";
            }
            std::cout << ")" << std::endl;
        }
        else
        {
            std::cout << sortedGlCallCount.first << ": " << sortedGlCallCount.second << std::endl;
        }
    }
    std::cout << "(" << story << ") End of summary of GL call counts" << std::endl << std::endl;
#endif
    Reset();
}

}  // namespace angle
