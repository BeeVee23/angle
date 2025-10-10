//
// Copyright 2025 The ANGLE Project Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.
//

// BookKeeper.cpp: Book keeper class to detect GL object leakages.

#include "common/BookKeeper.h"

#include <fcntl.h>
#include <stdlib.h>
#include <string.h>
#include <sys/types.h>
#include <unistd.h>
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <iostream>
#include <thread>
#include <vector>

namespace gl
{

BookKeeper *BookKeeper::mInstance = nullptr;

BookKeeper::BookKeeper()
{
    std::cout << "BookKeeper() = " << this << std::endl;
    mFilter = {
        // Buffer keywords
        {"eglPrepareSwapBuffersANGLE", 0},
        {"eglSwapBuffers", 0},
        {"glBindBuffer", 0},
        {"glBindBufferBase", 0},
        {"glBufferData", 0},
        {"glBufferSubData", 0},
        {"glDrawBuffers", 0},
        {"glFlushMappedBufferRange", 0},
        {"glGenBuffers", 0},
        {"glMapBufferRange", 0},
        {"glUnmapBuffer", 0},
        {"glDeleteBuffers", 0},

        // Texture keywords
        {"glActiveTexture", 0},
        {"glBindTexture", 0},
        {"glDeleteTextures", 0},
        {"glGenTextures", 0},

        // VertexArrays keywords
        {"glDeleteVertexArrays", 0},
        {"glGenVertexArrays", 0},

        // Framebuffer keywords
        {"glBindFramebuffer", 0},
        {"glDeleteFramebuffers", 0},
        {"glFramebufferRenderbuffer", 0},
        {"glFramebufferTexture2D", 0},
        {"glGenFramebuffers", 0},
        {"glInvalidateFramebuffer", 0},

        // Renderbuffer keywords
        {"glBindRenderbuffer", 0},
        {"glDeleteRenderbuffers", 0},
        {"glGenRenderbuffers", 0},
        {"glRenderbufferStorage", 0},

        // Shader keywords
        {"glAttachShader", 0},
        {"glCompileShader", 0},
        {"glCreateShader", 0},
        {"glDeleteShader", 0},
        {"glDetachShader", 0},
        {"glGetShaderiv", 0},
        {"glShaderSource", 0},

        // Program keywords
        {"glLinkProgram", 0},
        {"glCreateProgram", 0},
        {"glDeleteProgram", 0},
        {"glGetProgramInterfaceiv", 0},
        {"glGetProgramiv", 0},
        {"glUseProgram", 0},

        // Context keywords
        {"eglCreateContext", 0},
        {"eglDestroyContext", 0},
    };

    mCancellationPairs = {
        {"glCreateShader", "glDeleteShader"},
        {"glCreateProgram", "glDeleteProgram"},
        {"glGenRenderbuffers", "glDeleteRenderbuffers"},
        {"glGenTextures", "glDeleteTextures"},
        {"glGenBuffers", "glDeleteBuffers"},
    };

    std::ofstream bookKeepFile;
    bookKeepFile.open(kAngleBookKeepFilePath, std::ios::trunc | std::ios::out);
    if (!bookKeepFile.is_open())
    {
        std::cerr << "BookKeeper(): failed to open log file: " << kAngleBookKeepFilePath
                  << std::endl;
        return;
    }
    bookKeepFile << this << std::flush;
    bookKeepFile.close();
}

void BookKeeper::Reset()
{
    mGlLogs.clear();
    for (auto &filter : mFilter)
    {
        filter.second = 0;
    }
}

void BookKeeper::Append(const std::string &msg)
{
    std::string apiName = ExtractGlApiName(msg);
    auto it             = mFilter.find(apiName);
    if (it == mFilter.end())
    {
        return;
    }
    auto now         = std::chrono::system_clock::now();
    auto duration    = now.time_since_epoch();
    auto nanoseconds = std::chrono::duration_cast<std::chrono::nanoseconds>(duration);
    std::string args = ExtractArguments(msg);
    {
        std::unique_lock<std::mutex> lock(mMutex);
        mFilter[apiName]++;
        mGlLogs.push_back(GlLog(std::move(apiName), std::move(args), nanoseconds.count()));
    }
}

bool BookKeeper::IsGlLog(const std::string &msg)
{
    if ((msg.starts_with("egl") || msg.starts_with("gl")) && msg.ends_with(")"))
    {
        return true;
    }
    return false;
}

std::string BookKeeper::ExtractGlApiName(const std::string &msg)
{
    size_t idx = msg.find('(');
    if (idx != std::string::npos)
    {
        return msg.substr(0, idx);
    }
    return "";
}

std::string BookKeeper::ExtractArguments(const std::string &msg)
{
    size_t startPtr = msg.find('(') + 1;
    size_t endPtr   = msg.rfind(')');
    if (startPtr != std::string::npos && endPtr != std::string::npos && startPtr < endPtr)
    {
        return msg.substr(startPtr, endPtr - startPtr);
    }
    return "";
}

static bool sortByValue(const std::pair<std::string, uint64_t> &a,
                        const std::pair<std::string, uint64_t> &b)
{
    return a.second > b.second;
}

void BookKeeper::BookKeep()
{
    std::cout << "BookKeep(): mGlLogs=" << mGlLogs.size() << std::endl;

#if 0
    std::cout << "List of GL calls" << std::endl;
    for (auto& glLog: mGlLogs) {
        std::cout << "(" << glLog.mTimestamp << ") " << glLog.mApiName << "(" << glLog.mArguments << ")" << std::endl;
    }
    std::cout << "End of list of GL calls" << std::endl << std::endl;
#endif

    std::cout << "Summary of GL call counts:" << std::endl;

    std::vector<std::pair<std::string, uint64_t>> sortedGlCallCounts;
    for (auto &filter : mFilter)
    {
        sortedGlCallCounts.push_back(filter);
    }
    std::sort(sortedGlCallCounts.begin(), sortedGlCallCounts.end(), sortByValue);

    for (auto &sortedGlCallCount : sortedGlCallCounts)
    {
        auto it = mCancellationPairs.find(sortedGlCallCount.first);
        if (it != mCancellationPairs.end())
        {
            int64_t creationCount = mFilter[it->first];
            int64_t deletionCount = mFilter[it->second];
            int64_t balance       = deletionCount - creationCount;
            std::cout << sortedGlCallCount.first << ": " << sortedGlCallCount.second
                      << " (balance: " << balance << ")" << std::endl;
        }
        else
        {
            std::cout << sortedGlCallCount.first << ": " << sortedGlCallCount.second << std::endl;
        }
    }
    std::cout << "End of summary of GL call counts" << std::endl << std::endl;
    Reset();
}

void BookKeeper::PerformBookKeeping()
{
    std::ifstream bookKeepFile(kAngleBookKeepFilePath);
    if (!bookKeepFile.is_open())
    {
        std::cout << "PerformBookKeeping(): Unable to open log file: " << kAngleBookKeepFilePath
                  << std::endl;
        return;
    }
    std::string line;
    std::getline(bookKeepFile, line);
    bookKeepFile.close();

    BookKeeper *angleBookKeepPtr =
        reinterpret_cast<BookKeeper *>(std::stoull(line.c_str(), nullptr, 16));
    std::cout << "PerformBookKeeping() BookKeep pointer: " << angleBookKeepPtr << std::endl;
    angleBookKeepPtr->BookKeep();
}

BookKeeper *BookKeeper::GetInstance()
{
    if (mInstance == nullptr)
    {
        mInstance = new BookKeeper();
    }
    return mInstance;
}

}  // namespace gl
