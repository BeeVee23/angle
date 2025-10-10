//
// Copyright 2025 The ANGLE Project Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.
//

// book_keeper.h: Book keeper class to detect GL object leakages.

#ifndef COMMON_BOOK_KEEPER_H_
#define COMMON_BOOK_KEEPER_H_

#include "common/angleutils.h"

#include <cstdint>
#include <fstream>
#include <map>
#include <string>

namespace gl
{

class BookKeeper : angle::NonCopyable
{
  public:
    static constexpr char kAngleBookKeepFilePath[] = "/data/local/tmp/angle_book_keep.log";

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
    virtual ~BookKeeper();

    void Append(const std::string &msg);

    static bool IsGlLog(const std::string &msg);
    static std::string ExtractGlApiName(const std::string &msg);
    static uint64_t ExtractTimestamp(const std::string &msg);
    static std::string ExtractArguments(const std::string &msg);
    static void PerformBookKeeping();

    static BookKeeper *GetInstance();

  private:
    BookKeeper();

  private:
    static BookKeeper *mInstance;
    static std::map<std::string, uint64_t> mFilter;
    static std::map<std::string, std::string> mCancellationPairs;

    std::ofstream mBookKeepFile;
    size_t mCount;
};

}  // namespace gl

#endif  // COMMON_BOOK_KEEPER_H_
