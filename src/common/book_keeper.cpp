//
// Copyright 2025 The ANGLE Project Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.
//

// book_keeper.cpp: Book keeper class to detect GL object leakages.

#include "common/book_keeper.h"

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

std::map<std::string, uint64_t> BookKeeper::mFilter = {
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

std::map<std::string, std::string> BookKeeper::mCancellationPairs = {
    {"glCreateShader", "glDeleteShader"},
    {"glCreateProgram", "glDeleteProgram"},
    {"glGenRenderbuffers", "glDeleteRenderbuffers"},
    {"glGenTextures", "glDeleteTextures"},
    {"glGenBuffers", "glDeleteBuffers"},
};

BookKeeper::BookKeeper() : mCount(0)
{
    mBookKeepFile.open(kAngleBookKeepFilePath, std::ios::trunc | std::ios::out);
    if (!mBookKeepFile.is_open())
    {
        std::cerr << "BookKeeper(): failed to create log file: " << kAngleBookKeepFilePath
                  << std::endl;
    }
}

BookKeeper::~BookKeeper()
{
    if (mBookKeepFile.is_open())
    {
        mBookKeepFile.close();
    }
}

void BookKeeper::Append(const std::string &msg)
{
    if (mBookKeepFile.is_open())
    {
        auto now         = std::chrono::system_clock::now();
        auto duration    = now.time_since_epoch();
        auto nanoseconds = std::chrono::duration_cast<std::chrono::nanoseconds>(duration);
        mBookKeepFile << msg << "," << nanoseconds.count() << std::endl << std::flush;
        mCount++;
    }
    else
    {
        std::cerr << "Unable to add log to the file: \"" << msg << "\"" << std::endl;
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
    if (msg.starts_with("eglDestroy"))
    {
        printf("MERCK DEBUG: \"%s\"\n", msg.c_str());
    }
    size_t idx = msg.find('(');
    if (idx != std::string::npos)
    {
        return msg.substr(0, idx);
    }
    return "";
}

uint64_t BookKeeper::ExtractTimestamp(const std::string &msg)
{
    size_t idx = msg.rfind(',');
    if (idx != std::string::npos)
    {
        return std::stoull(msg.substr(idx + 1), nullptr, 10);
    }
    return 0;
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

void BookKeeper::PerformBookKeeping()
{
    uint64_t numAllCalls   = 0;
    uint64_t numOtherCalls = 0;
    std::vector<GlLog> logs;
    std::map<std::string, uint64_t> otherGlCalls;

    std::ifstream bookKeepFile(kAngleBookKeepFilePath);
    if (!bookKeepFile.is_open())
    {
        std::cout << "PerformBookKeeping(): Unable to open log file: " << kAngleBookKeepFilePath
                  << std::endl;
        return;
    }
    std::string line;
    while (std::getline(bookKeepFile, line))
    {
        numAllCalls++;
        std::string apiName = ExtractGlApiName(line);
        if (mFilter.find(apiName) != mFilter.end())
        {
            uint64_t timestamp = ExtractTimestamp(line);
            std::string args   = ExtractArguments(line);
            logs.push_back(GlLog(apiName, args, timestamp));
            mFilter[apiName]++;
        }
        else
        {
            numOtherCalls++;
            auto it = otherGlCalls.find(apiName);
            if (it == otherGlCalls.end())
            {
                otherGlCalls[apiName] = 1;
            }
            else
            {
                otherGlCalls[apiName]++;
            }
        }
    }
    bookKeepFile.close();

    double percent = static_cast<double>(logs.size()) / static_cast<double>(numAllCalls) * 100.0f;
    double percentOther =
        static_cast<double>(numOtherCalls) / static_cast<double>(numAllCalls) * 100.0f;
    std::cout << std::endl
              << "Number of GL calls (" << logs.size() << " of " << numAllCalls << ", " << percent
              << "%)" << std::endl;
    std::cout << "Number of other GL calls (" << numOtherCalls << " of " << numAllCalls << ", "
              << percentOther << "%)" << std::endl
              << std::endl;

#if 0
    std::cout << "List of GL calls" << std::endl;
    for (auto& log : logs) {
        std::cout << "(" << log.mTimestamp << ") " << log.mApiName << "(" << log.mArguments << ")" << std::endl;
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
        std::cout << sortedGlCallCount.first << ": " << sortedGlCallCount.second << std::endl;
    }
    std::cout << "End of summary of GL call counts" << std::endl << std::endl;

    std::cout << "Summary of other GL call counts:" << std::endl;
    std::vector<std::pair<std::string, uint64_t>> sortedOtherGlCallCounts;
    for (auto &otherGlCall : otherGlCalls)
    {
        sortedOtherGlCallCounts.push_back(otherGlCall);
    }
    std::sort(sortedOtherGlCallCounts.begin(), sortedOtherGlCallCounts.end(), sortByValue);
    for (auto &sortedOtherGlCallCount : sortedOtherGlCallCounts)
    {
        std::cout << sortedOtherGlCallCount.first << ": " << sortedOtherGlCallCount.second
                  << std::endl;
    }
    std::cout << "End of summary of other GL call counts" << std::endl << std::endl;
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
