//
// Copyright 2025 The ANGLE Project Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.
//

// BookKeeper.h: Book keeper class to detect GL object leakages.

#ifndef UTIL_BOOK_KEEPER_BOOK_KEEPER_H_
#define UTIL_BOOK_KEEPER_BOOK_KEEPER_H_

#include <cstdint>
#include <fstream>
#include <map>
#include <mutex>
#include <string>
#include <unordered_map>
#include <vector>

namespace angle
{

class BookKeeper
{
  public:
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
    BookKeeper();
    virtual ~BookKeeper() {}

    // Log an OpenGL API call.
    void Append(const std::string &msg);

    // Compute and see if any leak has ever happened.
    void BookKeep(const std::string &story);

    // Reset API counters and logs.
    void Reset();

  private:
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

}  // namespace angle

#endif  // UTIL_BOOK_KEEPER_BOOK_KEEPER_H_
