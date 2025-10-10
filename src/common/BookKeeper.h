//
// Copyright 2025 The ANGLE Project Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.
//

// BookKeeper.h: Book keeper class to detect GL object leakages.

#ifndef COMMON_BOOK_KEEPER_H_
#define COMMON_BOOK_KEEPER_H_

#include "common/angleutils.h"

#include <cstdint>
#include <fstream>
#include <map>
#include <string>
#include <unordered_map>
#include <vector>

namespace gl
{

class BookKeeper : angle::NonCopyable
{
  public:
    static constexpr char kAngleBookKeepFilePath[] = "/data/local/tmp/angle_book_keep_handler.log";

    struct GlLog
    {
        GlLog(std::string apiName, std::string arguments, uint64_t timestamp)
            : mApiName(apiName), mArguments(arguments), mTimestamp(timestamp)
        {}

        std::string mApiName;
        std::string mArguments;
        uint64_t mTimestamp;
    };

  public:
    virtual ~BookKeeper() {}

    // Log an OpenGL API call.
    void Append(const std::string &msg);

    // Compute and see if any leak has ever happened.
    void BookKeep(const std::string &story);

    // Reset API counters and logs.
    void Reset();

    // Check if the log text is of an OpenGL log.
    static bool IsGlLog(const std::string &msg);

    // Extract the OpenGL API name from the log string.
    static std::string ExtractGlApiName(const std::string &msg);

    // Extract the OpenGL API arguments from the log string.
    static std::string ExtractArguments(const std::string &msg);

    // Static function for the ANGLE trace to call at the end of an iteration.
    static void PerformBookKeeping(const std::string &story);

    // Return (or create and then return) the singleton instance for the ANGLE GL driver to log API
    // calls.
    static BookKeeper *GetInstance();

  private:
    BookKeeper();

  private:
    static BookKeeper *mInstance;

    // List of API names of interest.
    std::vector<std::string> mApisOfInterest;

    // Counters of called API.
    std::unordered_map<std::string, uint64_t> mApiCounts;

    // Pairs that the latter API cancels the former API's allocated resource.
    std::map<std::string, std::string> mCancellationPairs;

    // List of called API logs of an iteration.
    std::vector<GlLog> mGlLogs;

    // Lock to protect the insertion of the API logs and counters.
    std::mutex mMutex;
};

}  // namespace gl

#endif  // COMMON_BOOK_KEEPER_H_
