//
// Copyright 2018 The ANGLE Project Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.
//
// FastVector.h:
//   A vector class with a initial fixed size and variable growth.
//   Based on FixedVector.
//

#ifndef COMMON_FASTVECTOR_H_
#define COMMON_FASTVECTOR_H_

#include "bitset_utils.h"
#include "common/debug.h"

#include <algorithm>
#include <array>
#include <cstring>
#include <initializer_list>
#include <iostream>
#include <iterator>
#include <source_location>
#include <string>
#include <unordered_map>
#include <vector>

namespace angle
{
class VectorUsageStatisticData final
{
  public:
    VectorUsageStatisticData() = default;
    ~VectorUsageStatisticData() { ASSERT(mPayload.empty()); }

    void log()
    {
        ALOG("File:Line {{maxSize, allocCount} x repeatCount ... }\n");
        for (auto &item : mPayload)
        {
            std::ostringstream out;
            out << item.first;
            item.second.log(out);
            ALOG("%s\n", out.str().c_str());
        }
        mPayload.clear();
    }

    void add(const std::string &location, size_t maxSize, size_t allocCount)
    {
        mPayload[location].add(maxSize, allocCount);
    }

  private:
    class UsageDataArray final
    {
      public:
        UsageDataArray()  = default;
        ~UsageDataArray() = default;

        void add(size_t maxSize, size_t allocCount)
        {
            for (UsageData &data : mUsageData)
            {
                if (data.mMaxVectorSize == maxSize && data.mTotalAllocCount == allocCount)
                {
                    data.mRepeat++;
                    return;
                }
            }
            mUsageData.emplace_back(maxSize, allocCount, 1);
        }

        void log(std::ostringstream &out) const
        {
            out << "{";
            for (const UsageData &data : mUsageData)
            {
                out << "{" << data.mMaxVectorSize << ", " << data.mTotalAllocCount << " }x"
                    << data.mRepeat << ", ";
            }
            out << "}";
        }

      private:
        struct UsageData
        {
            size_t mMaxVectorSize;
            size_t mTotalAllocCount;
            size_t mRepeat;
        };
        std::vector<UsageData> mUsageData;
    };

    std::unordered_map<std::string, UsageDataArray> mPayload;
};

extern angle::VectorUsageStatisticData *gVectorUsageStatisticData;

template <class T, class Storage = std::vector<T>>
class CVector final
{
    class CVectorCapacityChangeDetector final
    {
      public:
        CVectorCapacityChangeDetector(CVector<T, Storage> *vector) : pCVector(vector)
        {
            mCapacityBefore = pCVector->capacity();
        }
        ~CVectorCapacityChangeDetector()
        {
            if (mCapacityBefore != pCVector->capacity() && !pCVector->empty())
            {
                pCVector->mAllocCount++;
            }
        }

      private:
        CVector<T, Storage> *pCVector;
        size_t mCapacityBefore;
    };

  public:
    typedef typename std::vector<T>::iterator iterator;
    typedef typename std::vector<T>::const_iterator const_iterator;
    typedef typename std::vector<T>::reverse_iterator reverse_iterator;
    typedef typename std::vector<T>::const_reverse_iterator const_reverse_iterator;
    typedef typename std::vector<T>::reference reference;
    typedef typename std::vector<T>::const_reference const_reference;
    typedef typename std::vector<T>::size_type size_type;
    typedef typename std::vector<T>::value_type value_type;

    CVector(const std::source_location location = std::source_location::current())
    {
        mSourceLocation = std::string(location.file_name()) + ":" + std::to_string(location.line());
        mMaxSize        = 0;
        mAllocCount     = 0;
    }
    explicit CVector(size_type count,
                     const std::source_location location = std::source_location::current())
        : mStorage(count)
    {
        mSourceLocation = std::string(location.file_name()) + ":" + std::to_string(location.line());
        mMaxSize        = mStorage.size();
        mAllocCount     = 1;
    }
    CVector(size_type count,
            const T &value,
            const std::source_location location = std::source_location::current())
        : mStorage(count, value)
    {
        mSourceLocation = std::string(location.file_name()) + ":" + std::to_string(location.line());
        mMaxSize        = mStorage.size();
        mAllocCount     = 1;
    }
    template <class InputIt>
    CVector(InputIt first,
            InputIt last,
            const std::source_location location = std::source_location::current())
        : mStorage(first, last)
    {
        mSourceLocation = std::string(location.file_name()) + ":" + std::to_string(location.line());
        mMaxSize        = mStorage.size();
        mAllocCount     = 1;
    }

    CVector(std::initializer_list<T> init,
            const std::source_location location = std::source_location::current())
        : mStorage(init)
    {
        mSourceLocation = std::string(location.file_name()) + ":" + std::to_string(location.line());
        mMaxSize        = mStorage.size();
        mAllocCount     = 1;
    }
    CVector(const CVector &other) : mStorage(other.mStorage), mSourceLocation(other.mSourceLocation)
    {
        mMaxSize    = mStorage.size();
        mAllocCount = 1;
    }
    CVector(CVector &&other)
        : mStorage(std::move(other.mStorage)), mSourceLocation(other.mSourceLocation)
    {
        mMaxSize    = mStorage.size();
        mAllocCount = 1;
        other.registerAllocCount();
    }

    ~CVector() { registerAllocCount(); }

    CVector &operator=(const CVector &other)
    {
        registerAllocCount();
        mStorage    = other.mStorage;
        mMaxSize    = std::max(mMaxSize, mStorage.size());
        mAllocCount = 1;
        return *this;
    }
    CVector &operator=(CVector &&other)
    {
        registerAllocCount();
        other.registerAllocCount();
        mStorage    = std::move(other.mStorage);
        mMaxSize    = std::max(mMaxSize, mStorage.size());
        mAllocCount = 1;
        return *this;
    }

    Storage &storage() { return mStorage; }
    const Storage &storage() const { return mStorage; }
    void setSourceLocationName(const std::string &locationName) { mSourceLocation = locationName; }

    bool empty() const { return mStorage.empty(); }
    size_type size() const { return mStorage.size(); }
    size_type max_size() const { return mStorage.max_size(); }
    void reserve(size_t new_cap)
    {
        CVectorCapacityChangeDetector detector(this);
        mStorage.reserve(new_cap);
    }
    size_type capacity() const { return mStorage.capacity(); }

    void assign(size_type count, const T &value)
    {
        CVectorCapacityChangeDetector detector(this);
        mStorage.assign(count, value);
    }
    template <class InputIt>
    void assign(InputIt first, InputIt last)
    {
        CVectorCapacityChangeDetector detector(this);
        mStorage.assign(first, last);
    }

    reference at(size_type pos) { return mStorage.at(pos); }
    const_reference at(size_type pos) const { return mStorage.at(pos); }
    reference operator[](size_type pos) { return mStorage[pos]; }
    const_reference operator[](size_type pos) const { return mStorage[pos]; }
    reference front() { return mStorage.front(); }
    const_reference front() const { return mStorage.front(); }
    reference back() { return mStorage.back(); }
    const_reference back() const { return mStorage.back(); }
    T *data() { return mStorage.data(); }
    const T *data() const { return mStorage.data(); }

    iterator begin() { return mStorage.begin(); }
    const_iterator begin() const { return mStorage.begin(); }
    const_iterator cbegin() const { return mStorage.cbegin(); }
    iterator end() { return mStorage.end(); }
    const_iterator end() const { return mStorage.end(); }
    const_iterator cend() const { return mStorage.cend(); }
    reverse_iterator rbegin() { return mStorage.rbegin(); }
    const_reverse_iterator rbegin() const { return mStorage.rbegin(); }
    const_reverse_iterator crbegin() const noexcept { return mStorage.crbegin(); }
    reverse_iterator rend() { return mStorage.rend(); }
    const_reverse_iterator rend() const { return mStorage.rend(); }
    const_reverse_iterator crend() const noexcept { return mStorage.crend(); }

    void clear() { mStorage.clear(); }
    template <class... Args>
    iterator emplace(const_iterator pos, Args &&...args)
    {
        CVectorCapacityChangeDetector detector(this);
        iterator iter = mStorage.emplace(pos, args...);
        mMaxSize      = std::max(mMaxSize, mStorage.size());
        return iter;
    }
    iterator erase(iterator pos)
    {
        CVectorCapacityChangeDetector detector(this);
        return mStorage.erase(pos);
    }
    iterator erase(const_iterator pos)
    {
        CVectorCapacityChangeDetector detector(this);
        return mStorage.erase(pos);
    }
    iterator erase(iterator first, iterator last)
    {
        CVectorCapacityChangeDetector detector(this);
        iterator it = mStorage.erase(first, last);
        return it;
    }
    void push_back(const T &value)
    {
        CVectorCapacityChangeDetector detector(this);
        mStorage.push_back(value);
        mMaxSize = std::max(mMaxSize, mStorage.size());
    }
    void push_back(T &&value)
    {
        CVectorCapacityChangeDetector detector(this);
        mStorage.push_back(std::move(value));
        mMaxSize = std::max(mMaxSize, mStorage.size());
    }
    template <class... Args>
    reference emplace_back(Args &&...args)
    {
        CVectorCapacityChangeDetector detector(this);
        reference ref = mStorage.emplace_back(std::forward<Args>(args)...);
        mMaxSize      = std::max(mMaxSize, mStorage.size());
        return ref;
    }
    template <class InputIt>
    iterator insert(const_iterator pos, InputIt first, InputIt last)
    {
        CVectorCapacityChangeDetector detector(this);
        iterator iter = mStorage.insert(pos, first, last);
        mMaxSize      = std::max(mMaxSize, mStorage.size());
        return iter;
    }
    iterator insert(const_iterator pos, T &&value)
    {
        CVectorCapacityChangeDetector detector(this);
        iterator iter = mStorage.insert(pos, std::move(value));
        mMaxSize      = std::max(mMaxSize, mStorage.size());
        return iter;
    }

    void resize(size_type count)
    {
        CVectorCapacityChangeDetector detector(this);
        mMaxSize = std::max(mMaxSize, count);
        mStorage.resize(count);
    }
    void resize(size_type count, const value_type &value)
    {
        CVectorCapacityChangeDetector detector(this);
        mMaxSize = std::max(mMaxSize, count);
        mStorage.resize(count, value);
    }
    void pop_back()
    {
        CVectorCapacityChangeDetector detector(this);
        mStorage.pop_back();
    }
    void swap(CVector &other)
    {
        mStorage.swap(other.mStorage);

        size_type t    = mMaxSize;
        mMaxSize       = other.mMaxSize;
        other.mMaxSize = t;

        t                 = mAllocCount;
        mAllocCount       = other.mAllocCount;
        other.mAllocCount = t;
    }

    void registerAllocCount()
    {
        if (mAllocCount > 1)
        {
            if (gVectorUsageStatisticData != nullptr)
            {
                gVectorUsageStatisticData->add(mSourceLocation, mMaxSize, mAllocCount);
            }
        }
        mMaxSize    = 0;
        mAllocCount = 0;
    }

  private:
    Storage mStorage;
    size_type mMaxSize;
    size_t mAllocCount;
    std::string mSourceLocation;
};

template <class Iter>
class WrapIter
{
  public:
    typedef Iter iterator_type;
    typedef typename std::iterator_traits<iterator_type>::value_type value_type;
    typedef typename std::iterator_traits<iterator_type>::difference_type difference_type;
    typedef typename std::iterator_traits<iterator_type>::pointer pointer;
    typedef typename std::iterator_traits<iterator_type>::reference reference;
    typedef typename std::iterator_traits<iterator_type>::iterator_category iterator_category;

    WrapIter() : mIter() {}
    WrapIter(const WrapIter &x)            = default;
    WrapIter &operator=(const WrapIter &x) = default;
    WrapIter(const Iter &iter) : mIter(iter) {}
    ~WrapIter() = default;

    bool operator==(const WrapIter &x) const { return mIter == x.mIter; }
    bool operator!=(const WrapIter &x) const { return mIter != x.mIter; }
    bool operator<(const WrapIter &x) const { return mIter < x.mIter; }
    bool operator<=(const WrapIter &x) const { return mIter <= x.mIter; }
    bool operator>(const WrapIter &x) const { return mIter > x.mIter; }
    bool operator>=(const WrapIter &x) const { return mIter >= x.mIter; }

    WrapIter &operator++()
    {
        mIter++;
        return *this;
    }

    WrapIter operator++(int)
    {
        WrapIter tmp(mIter);
        mIter++;
        return tmp;
    }

    WrapIter operator+(difference_type n)
    {
        WrapIter tmp(mIter);
        tmp.mIter += n;
        return tmp;
    }

    WrapIter operator-(difference_type n)
    {
        WrapIter tmp(mIter);
        tmp.mIter -= n;
        return tmp;
    }

    difference_type operator-(const WrapIter &x) const { return mIter - x.mIter; }

    iterator_type operator->() const { return mIter; }

    reference operator*() const { return *mIter; }

  private:
    iterator_type mIter;
};

template <class T, size_t N, class Storage = std::array<T, N>>
class FastVector final
{
  public:
    using value_type      = typename Storage::value_type;
    using size_type       = typename Storage::size_type;
    using reference       = typename Storage::reference;
    using const_reference = typename Storage::const_reference;
    using pointer         = typename Storage::pointer;
    using const_pointer   = typename Storage::const_pointer;
    using iterator        = WrapIter<T *>;
    using const_iterator  = WrapIter<const T *>;

    // This class does not call destructors when resizing down (for performance reasons).
    static_assert(std::is_trivially_destructible_v<value_type>);

    FastVector(const std::source_location location = std::source_location::current());
    FastVector(size_type count,
               const value_type &value,
               const std::source_location location = std::source_location::current());
    FastVector(size_type count,
               const std::source_location location = std::source_location::current());

    FastVector(const FastVector<T, N, Storage> &other,
               const std::source_location location = std::source_location::current());
    FastVector(FastVector<T, N, Storage> &&other,
               const std::source_location location = std::source_location::current());
    FastVector(std::initializer_list<value_type> init,
               const std::source_location location = std::source_location::current());

    template <class InputIt, std::enable_if_t<!std::is_integral<InputIt>::value, bool> = true>
    FastVector(InputIt first,
               InputIt last,
               const std::source_location location = std::source_location::current());

    FastVector<T, N, Storage> &operator=(const FastVector<T, N, Storage> &other);
    FastVector<T, N, Storage> &operator=(FastVector<T, N, Storage> &&other);
    FastVector<T, N, Storage> &operator=(std::initializer_list<value_type> init);

    ~FastVector();

    reference at(size_type pos);
    const_reference at(size_type pos) const;

    reference operator[](size_type pos);
    const_reference operator[](size_type pos) const;

    pointer data();
    const_pointer data() const;

    iterator begin();
    const_iterator begin() const;

    iterator end();
    const_iterator end() const;

    bool empty() const;
    size_type size() const;

    void clear();

    void push_back(const value_type &value);
    void push_back(value_type &&value);

    template <typename... Args>
    void emplace_back(Args &&...args);

    void pop_back();

    reference front();
    const_reference front() const;

    reference back();
    const_reference back() const;

    void swap(FastVector<T, N, Storage> &other);
    void resetWithRawData(size_type count, const uint8_t *data);

    void resize(size_type count);
    void resize(size_type count, const value_type &value);

    // Only for use with non trivially constructible types.
    // When increasing size, new elements may have previous values. Use with caution in cases when
    // initialization of new elements is not required (will be explicitly initialized later), or
    // is never resizing down (not possible to reuse previous values).
    void resize_maybe_value_reuse(size_type count);
    // Only for use with non trivially constructible types.
    // No new elements added, so this function is safe to use. Generates ASSERT() if try resize up.
    void resize_down(size_type count);

    void reserve(size_type count);

    // Specialty function that removes a known element and might shuffle the list.
    void remove_and_permute(const value_type &element);
    void remove_and_permute(iterator pos);

  private:
    void assign_from_initializer_list(std::initializer_list<value_type> init);
    void ensure_capacity(size_t capacity);
    void increase_capacity(size_t capacity);
    bool uses_fixed_storage() const;
    void resize_impl(size_type count);

    void registerAllocCount()
    {
        if (mAllocCount > 1)
        {
            if (gVectorUsageStatisticData != nullptr)
            {
                gVectorUsageStatisticData->add(mSourceLocation, mMaxSize, mAllocCount);
            }
        }
        mMaxSize    = 0;
        mAllocCount = 0;
    }

    Storage mFixedStorage;
    pointer mData           = mFixedStorage.data();
    size_type mSize         = 0;
    size_type mReservedSize = N;

    size_type mMaxSize;
    size_t mAllocCount;
    std::string mSourceLocation;
};

template <class T, size_t N, class StorageN, size_t M, class StorageM>
bool operator==(const FastVector<T, N, StorageN> &a, const FastVector<T, M, StorageM> &b)
{
    return a.size() == b.size() && std::equal(a.begin(), a.end(), b.begin());
}

template <class T, size_t N, class StorageN, size_t M, class StorageM>
bool operator!=(const FastVector<T, N, StorageN> &a, const FastVector<T, M, StorageM> &b)
{
    return !(a == b);
}

template <class T, size_t N, class Storage>
ANGLE_INLINE bool FastVector<T, N, Storage>::uses_fixed_storage() const
{
    return mData == mFixedStorage.data();
}

template <class T, size_t N, class Storage>
FastVector<T, N, Storage>::FastVector(const std::source_location location)
    : mMaxSize(0), mAllocCount(0)
{
    mSourceLocation = std::string(location.file_name()) + ":" + std::to_string(location.line());
}

template <class T, size_t N, class Storage>
FastVector<T, N, Storage>::FastVector(size_type count,
                                      const value_type &value,
                                      const std::source_location location)
    : mMaxSize(0), mAllocCount(0)
{
    ensure_capacity(count);
    mSize = count;
    std::fill(begin(), end(), value);
    mMaxSize        = std::max(mMaxSize, mSize);
    mSourceLocation = std::string(location.file_name()) + ":" + std::to_string(location.line());
}

template <class T, size_t N, class Storage>
FastVector<T, N, Storage>::FastVector(size_type count, const std::source_location location)
    : mMaxSize(0), mAllocCount(0)
{
    ensure_capacity(count);
    mSize = count;
    mMaxSize        = std::max(mMaxSize, mSize);
    mSourceLocation = std::string(location.file_name()) + ":" + std::to_string(location.line());
}

template <class T, size_t N, class Storage>
FastVector<T, N, Storage>::FastVector(const FastVector<T, N, Storage> &other,
                                      const std::source_location location)
    : FastVector(other.begin(), other.end(), location)
{
    mMaxSize        = std::max(mMaxSize, mSize);
    mSourceLocation = std::string(location.file_name()) + ":" + std::to_string(location.line());
}

template <class T, size_t N, class Storage>
FastVector<T, N, Storage>::FastVector(FastVector<T, N, Storage> &&other,
                                      const std::source_location location)
    : FastVector(location)
{
    swap(other);
    mMaxSize        = std::max(mMaxSize, mSize);
    mSourceLocation = std::string(location.file_name()) + ":" + std::to_string(location.line());
}

template <class T, size_t N, class Storage>
FastVector<T, N, Storage>::FastVector(std::initializer_list<value_type> init,
                                      const std::source_location location)
    : mMaxSize(0), mAllocCount(0)
{
    assign_from_initializer_list(init);
    mMaxSize        = std::max(mMaxSize, mSize);
    mSourceLocation = std::string(location.file_name()) + ":" + std::to_string(location.line());
}

template <class T, size_t N, class Storage>
template <class InputIt, std::enable_if_t<!std::is_integral<InputIt>::value, bool>>
FastVector<T, N, Storage>::FastVector(InputIt first,
                                      InputIt last,
                                      const std::source_location location)
    : mMaxSize(0), mAllocCount(0)
{
    size_t newSize = last - first;
    ensure_capacity(newSize);
    mSize = newSize;
    std::copy(first, last, begin());
    mMaxSize        = std::max(mMaxSize, mSize);
    mSourceLocation = std::string(location.file_name()) + ":" + std::to_string(location.line());
}

template <class T, size_t N, class Storage>
FastVector<T, N, Storage> &FastVector<T, N, Storage>::operator=(
    const FastVector<T, N, Storage> &other)
{
    ensure_capacity(other.mSize);
    mSize = other.mSize;
    std::copy(other.begin(), other.end(), begin());
    mMaxSize = std::max(mMaxSize, mSize);
    return *this;
}

template <class T, size_t N, class Storage>
FastVector<T, N, Storage> &FastVector<T, N, Storage>::operator=(FastVector<T, N, Storage> &&other)
{
    swap(other);
    mMaxSize = std::max(mMaxSize, mSize);
    return *this;
}

template <class T, size_t N, class Storage>
FastVector<T, N, Storage> &FastVector<T, N, Storage>::operator=(
    std::initializer_list<value_type> init)
{
    assign_from_initializer_list(init);
    mMaxSize = std::max(mMaxSize, mSize);
    return *this;
}

template <class T, size_t N, class Storage>
FastVector<T, N, Storage>::~FastVector()
{
    clear();
    if (!uses_fixed_storage())
    {
        delete[] mData;
    }
    registerAllocCount();
}

template <class T, size_t N, class Storage>
typename FastVector<T, N, Storage>::reference FastVector<T, N, Storage>::at(size_type pos)
{
    ASSERT(pos < mSize);
    return mData[pos];
}

template <class T, size_t N, class Storage>
typename FastVector<T, N, Storage>::const_reference FastVector<T, N, Storage>::at(
    size_type pos) const
{
    ASSERT(pos < mSize);
    return mData[pos];
}

template <class T, size_t N, class Storage>
ANGLE_INLINE typename FastVector<T, N, Storage>::reference FastVector<T, N, Storage>::operator[](
    size_type pos)
{
    ASSERT(pos < mSize);
    return mData[pos];
}

template <class T, size_t N, class Storage>
ANGLE_INLINE typename FastVector<T, N, Storage>::const_reference
FastVector<T, N, Storage>::operator[](size_type pos) const
{
    ASSERT(pos < mSize);
    return mData[pos];
}

template <class T, size_t N, class Storage>
ANGLE_INLINE typename FastVector<T, N, Storage>::const_pointer
angle::FastVector<T, N, Storage>::data() const
{
    return mData;
}

template <class T, size_t N, class Storage>
ANGLE_INLINE typename FastVector<T, N, Storage>::pointer angle::FastVector<T, N, Storage>::data()
{
    return mData;
}

template <class T, size_t N, class Storage>
ANGLE_INLINE typename FastVector<T, N, Storage>::iterator FastVector<T, N, Storage>::begin()
{
    return mData;
}

template <class T, size_t N, class Storage>
ANGLE_INLINE typename FastVector<T, N, Storage>::const_iterator FastVector<T, N, Storage>::begin()
    const
{
    return mData;
}

template <class T, size_t N, class Storage>
ANGLE_INLINE typename FastVector<T, N, Storage>::iterator FastVector<T, N, Storage>::end()
{
    return mData + mSize;
}

template <class T, size_t N, class Storage>
ANGLE_INLINE typename FastVector<T, N, Storage>::const_iterator FastVector<T, N, Storage>::end()
    const
{
    return mData + mSize;
}

template <class T, size_t N, class Storage>
ANGLE_INLINE bool FastVector<T, N, Storage>::empty() const
{
    return mSize == 0;
}

template <class T, size_t N, class Storage>
ANGLE_INLINE typename FastVector<T, N, Storage>::size_type FastVector<T, N, Storage>::size() const
{
    return mSize;
}

template <class T, size_t N, class Storage>
void FastVector<T, N, Storage>::clear()
{
    resize_impl(0);
}

template <class T, size_t N, class Storage>
ANGLE_INLINE void FastVector<T, N, Storage>::push_back(const value_type &value)
{
    if (mSize == mReservedSize)
        ensure_capacity(mSize + 1);
    mData[mSize++] = value;
    mMaxSize       = std::max(mMaxSize, mSize);
}

template <class T, size_t N, class Storage>
ANGLE_INLINE void FastVector<T, N, Storage>::push_back(value_type &&value)
{
    emplace_back(std::move(value));
}

template <class T, size_t N, class Storage>
template <typename... Args>
ANGLE_INLINE void FastVector<T, N, Storage>::emplace_back(Args &&...args)
{
    if (mSize == mReservedSize)
        ensure_capacity(mSize + 1);
    mData[mSize++] = std::move(T(std::forward<Args>(args)...));
    mMaxSize       = std::max(mMaxSize, mSize);
}

template <class T, size_t N, class Storage>
ANGLE_INLINE void FastVector<T, N, Storage>::pop_back()
{
    ASSERT(mSize > 0);
    mSize--;
}

template <class T, size_t N, class Storage>
ANGLE_INLINE typename FastVector<T, N, Storage>::reference FastVector<T, N, Storage>::front()
{
    ASSERT(mSize > 0);
    return mData[0];
}

template <class T, size_t N, class Storage>
ANGLE_INLINE typename FastVector<T, N, Storage>::const_reference FastVector<T, N, Storage>::front()
    const
{
    ASSERT(mSize > 0);
    return mData[0];
}

template <class T, size_t N, class Storage>
ANGLE_INLINE typename FastVector<T, N, Storage>::reference FastVector<T, N, Storage>::back()
{
    ASSERT(mSize > 0);
    return mData[mSize - 1];
}

template <class T, size_t N, class Storage>
ANGLE_INLINE typename FastVector<T, N, Storage>::const_reference FastVector<T, N, Storage>::back()
    const
{
    ASSERT(mSize > 0);
    return mData[mSize - 1];
}

template <class T, size_t N, class Storage>
void FastVector<T, N, Storage>::swap(FastVector<T, N, Storage> &other)
{
    std::swap(mSize, other.mSize);

    pointer tempData = other.mData;
    if (uses_fixed_storage())
        other.mData = other.mFixedStorage.data();
    else
        other.mData = mData;
    if (tempData == other.mFixedStorage.data())
        mData = mFixedStorage.data();
    else
        mData = tempData;
    std::swap(mReservedSize, other.mReservedSize);

    if (uses_fixed_storage() || other.uses_fixed_storage())
        std::swap(mFixedStorage, other.mFixedStorage);

    std::swap(mMaxSize, other.mMaxSize);
    std::swap(mAllocCount, other.mAllocCount);
}

template <class T, size_t N, class Storage>
void FastVector<T, N, Storage>::resetWithRawData(size_type count, const uint8_t *data)
{
    static_assert(std::is_trivially_copyable<value_type>(),
                  "This is a special method for trivially copyable types.");
    ASSERT(count > 0 && data != nullptr);
    resize_impl(count);
    std::memcpy(mData, data, count * sizeof(value_type));
}

template <class T, size_t N, class Storage>
ANGLE_INLINE void FastVector<T, N, Storage>::resize(size_type count)
{
    // Trivially constructible types will have undefined values when created therefore reusing
    // previous values after resize should not be a problem..
    static_assert(std::is_trivially_constructible_v<value_type>,
                  "For non trivially constructible types please use: resize(count, value), "
                  "resize_maybe_value_reuse(count), or resize_down(count) methods.");
    resize_impl(count);
}

template <class T, size_t N, class Storage>
ANGLE_INLINE void FastVector<T, N, Storage>::resize_maybe_value_reuse(size_type count)
{
    static_assert(!std::is_trivially_constructible_v<value_type>,
                  "This is a special method for non trivially constructible types. "
                  "Please use regular resize(count) method.");
    resize_impl(count);
}

template <class T, size_t N, class Storage>
ANGLE_INLINE void FastVector<T, N, Storage>::resize_down(size_type count)
{
    static_assert(!std::is_trivially_constructible_v<value_type>,
                  "This is a special method for non trivially constructible types. "
                  "Please use regular resize(count) method.");
    ASSERT(count <= mSize);
    mSize = count;
    mMaxSize = std::max(mMaxSize, mSize);
}

template <class T, size_t N, class Storage>
void FastVector<T, N, Storage>::resize_impl(size_type count)
{
    if (count > mSize)
    {
        ensure_capacity(count);
    }
    mSize = count;
    mMaxSize = std::max(mMaxSize, mSize);
}

template <class T, size_t N, class Storage>
void FastVector<T, N, Storage>::resize(size_type count, const value_type &value)
{
    if (count > mSize)
    {
        ensure_capacity(count);
        std::fill(mData + mSize, mData + count, value);
    }
    mSize = count;
    mMaxSize = std::max(mMaxSize, mSize);
}

template <class T, size_t N, class Storage>
void FastVector<T, N, Storage>::reserve(size_type count)
{
    ensure_capacity(count);
}

template <class T, size_t N, class Storage>
void FastVector<T, N, Storage>::assign_from_initializer_list(std::initializer_list<value_type> init)
{
    ensure_capacity(init.size());
    mSize        = init.size();
    size_t index = 0;
    for (auto &value : init)
    {
        mData[index++] = value;
    }
    mMaxSize = std::max(mMaxSize, mSize);
}

template <class T, size_t N, class Storage>
ANGLE_INLINE void FastVector<T, N, Storage>::remove_and_permute(const value_type &element)
{
    size_t len = mSize - 1;
    for (size_t index = 0; index < len; ++index)
    {
        if (mData[index] == element)
        {
            mData[index] = std::move(mData[len]);
            break;
        }
    }
    pop_back();
}

template <class T, size_t N, class Storage>
ANGLE_INLINE void FastVector<T, N, Storage>::remove_and_permute(iterator pos)
{
    ASSERT(pos >= begin());
    ASSERT(pos < end());
    size_t len = mSize - 1;
    *pos       = std::move(mData[len]);
    pop_back();
}

template <class T, size_t N, class Storage>
void FastVector<T, N, Storage>::ensure_capacity(size_t capacity)
{
    // We have a minimum capacity of N.
    if (mReservedSize < capacity)
    {
        increase_capacity(capacity);
    }
}

template <class T, size_t N, class Storage>
ANGLE_NOINLINE void FastVector<T, N, Storage>::increase_capacity(size_t capacity)
{
    ASSERT(capacity > N);
    size_type newSize = std::max(mReservedSize, N);
    while (newSize < capacity)
    {
        newSize *= 2;
    }

    pointer newData = new value_type[newSize];

    if (mSize > 0)
    {
        std::move(begin(), end(), newData);
        mAllocCount++;
    }

    if (!uses_fixed_storage())
    {
        delete[] mData;
    }

    mData         = newData;
    mReservedSize = newSize;
}

template <class Value, size_t N, class Storage = FastVector<Value, N>>
class FastMap final
{
  public:
    using value_type      = typename Storage::value_type;
    using size_type       = typename Storage::size_type;
    using reference       = typename Storage::reference;
    using const_reference = typename Storage::const_reference;
    using pointer         = typename Storage::pointer;
    using const_pointer   = typename Storage::const_pointer;
    using iterator        = typename Storage::iterator;
    using const_iterator  = typename Storage::const_iterator;

    FastMap() {}
    ~FastMap() {}

    Value &operator[](uint32_t key)
    {
        if (mData.size() <= key)
        {
            mData.resize(key + 1, {});
        }
        return at(key);
    }

    const Value &operator[](uint32_t key) const { return at(key); }

    Value &at(uint32_t key)
    {
        ASSERT(key < mData.size());
        return mData[key];
    }

    const Value &at(uint32_t key) const
    {
        ASSERT(key < mData.size());
        return mData[key];
    }

    void clear() { mData.clear(); }

    void resetWithRawData(size_type count, const uint8_t *data)
    {
        mData.resetWithRawData(count, data);
    }

    bool empty() const { return mData.empty(); }
    size_t size() const { return mData.size(); }

    const Value *data() const { return mData.data(); }

    bool operator==(const FastMap<Value, N> &other) const
    {
        return (size() == other.size()) &&
               (memcmp(data(), other.data(), size() * sizeof(Value)) == 0);
    }

    iterator begin() { return mData.begin(); }
    const_iterator begin() const { return mData.begin(); }

    iterator end() { return mData.end(); }
    const_iterator end() const { return mData.end(); }

  private:
    FastVector<Value, N> mData;
};

template <class Key, class Value, size_t N>
class FlatUnorderedMap final
{
  public:
    using Pair           = std::pair<Key, Value>;
    using Storage        = FastVector<Pair, N>;
    using iterator       = typename Storage::iterator;
    using const_iterator = typename Storage::const_iterator;

    FlatUnorderedMap()  = default;
    ~FlatUnorderedMap() = default;

    iterator begin() { return mData.begin(); }
    const_iterator begin() const { return mData.begin(); }
    iterator end() { return mData.end(); }
    const_iterator end() const { return mData.end(); }

    iterator find(const Key &key)
    {
        for (auto it = mData.begin(); it != mData.end(); ++it)
        {
            if (it->first == key)
            {
                return it;
            }
        }
        return mData.end();
    }

    const_iterator find(const Key &key) const
    {
        for (auto it = mData.begin(); it != mData.end(); ++it)
        {
            if (it->first == key)
            {
                return it;
            }
        }
        return mData.end();
    }

    Value &operator[](const Key &key)
    {
        iterator it = find(key);
        if (it != end())
        {
            return it->second;
        }

        mData.push_back(Pair(key, {}));
        return mData.back().second;
    }

    void insert(Pair pair)
    {
        ASSERT(!contains(pair.first));
        mData.push_back(std::move(pair));
    }

    void insert(const Key &key, Value value) { insert(Pair(key, value)); }

    void erase(iterator pos) { mData.remove_and_permute(pos); }

    bool contains(const Key &key) const { return find(key) != end(); }

    void clear() { mData.clear(); }

    bool get(const Key &key, Value *value) const
    {
        auto it = find(key);
        if (it != end())
        {
            *value = it->second;
            return true;
        }
        return false;
    }

    bool empty() const { return mData.empty(); }
    size_t size() const { return mData.size(); }

  private:
    FastVector<Pair, N> mData;
};

template <class T, size_t N>
class FlatUnorderedSet final
{
  public:
    using Storage        = FastVector<T, N>;
    using iterator       = typename Storage::iterator;
    using const_iterator = typename Storage::const_iterator;

    FlatUnorderedSet()  = default;
    ~FlatUnorderedSet() = default;

    iterator begin() { return mData.begin(); }
    const_iterator begin() const { return mData.begin(); }
    iterator end() { return mData.end(); }
    const_iterator end() const { return mData.end(); }

    iterator find(const T &value)
    {
        for (auto it = mData.begin(); it != mData.end(); ++it)
        {
            if (*it == value)
            {
                return it;
            }
        }
        return mData.end();
    }

    const_iterator find(const T &value) const
    {
        for (auto it = mData.begin(); it != mData.end(); ++it)
        {
            if (*it == value)
            {
                return it;
            }
        }
        return mData.end();
    }

    bool empty() const { return mData.empty(); }

    void insert(const T &value)
    {
        ASSERT(!contains(value));
        mData.push_back(value);
    }

    void erase(const T &value)
    {
        ASSERT(contains(value));
        mData.remove_and_permute(value);
    }

    void remove(const T &value) { erase(value); }

    bool contains(const T &value) const { return find(value) != end(); }

    void clear() { mData.clear(); }

    bool operator==(const FlatUnorderedSet<T, N> &other) const { return mData == other.mData; }

  private:
    Storage mData;
};
}  // namespace angle

#endif  // COMMON_FASTVECTOR_H_
