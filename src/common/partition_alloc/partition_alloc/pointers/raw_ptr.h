// Copyright 2026 The ANGLE Project Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef ANGLE_PARTITION_ALLOC_PARTITION_ALLOC_POINTERS_RAW_PTR_H_
#define ANGLE_PARTITION_ALLOC_PARTITION_ALLOC_POINTERS_RAW_PTR_H_

// `raw_ptr<T>` is a non-owning smart pointer that has improved memory-safety
// over raw pointers. See the documentation for details:
// https://source.chromium.org/chromium/chromium/src/+/main:base/memory/raw_ptr.md
//
// Here, ANGLE provides a "no-op" implementation, because partition_alloc
// dependency is missing.

#include <cstddef>
#include <cstdint>
#include <functional>
#include <type_traits>
#include <utility>

#include "common/unsafe_buffers.h"

// ANGLE-specific: We don't have dawn/common/Compiler.h.
// We can use src/common/platform.h or just define what we need.
#if defined(__GNUC__) || defined(__clang__)
#    define ANGLE_FORCE_INLINE __attribute__((always_inline)) inline
#elif defined(_MSC_VER)
#    define ANGLE_FORCE_INLINE __forceinline
#else
#    define ANGLE_FORCE_INLINE inline
#endif

#if defined(__clang__)
#    define ANGLE_TRIVIAL_ABI [[clang::trivial_abi]]
#    define ANGLE_GSL_POINTER [[gsl::Pointer]]
#else
#    define ANGLE_TRIVIAL_ABI
#    define ANGLE_GSL_POINTER
#endif

#include "partition_alloc/pointers/raw_ptr_exclusion.h"

namespace partition_alloc::internal {
using RawPtrTraits = int;

// This type trait verifies a type can be used as a pointer offset.
//
// We support pointer offsets in signed (ptrdiff_t) or unsigned (size_t) values.
// Smaller types are also allowed.
template <typename Z>
static constexpr bool is_offset_type = std::is_integral_v<Z> && sizeof(Z) <= sizeof(ptrdiff_t);

// `raw_ptr<T>` is a non-owning smart pointer that has improved memory-safety
// over raw pointers. See the documentation for details:
// https://source.chromium.org/chromium/chromium/src/+/main:base/memory/raw_ptr.md
//
// raw_ptr<T> is marked as [[gsl::Pointer]] which allows the compiler to catch
// some bugs where the raw_ptr holds a dangling pointer to a temporary object.
// However the [[gsl::Pointer]] analysis expects that such types do not have a
// non-default move constructor/assignment. Thus, it's possible to get an error
// where the pointer is not actually dangling, and have to work around the
// compiler. We have not managed to construct such an example in Chromium yet.
template <typename T, RawPtrTraits Traits = 0>
class ANGLE_TRIVIAL_ABI ANGLE_GSL_POINTER raw_ptr {
  public:
    ANGLE_FORCE_INLINE constexpr raw_ptr() noexcept = default;

    // Deliberately implicit, because raw_ptr is supposed to resemble raw ptr.
    // NOLINTNEXTLINE
    ANGLE_FORCE_INLINE constexpr raw_ptr(std::nullptr_t) noexcept {}

    // Deliberately implicit, because raw_ptr is supposed to resemble raw ptr.
    // NOLINTNEXTLINE
    ANGLE_FORCE_INLINE constexpr raw_ptr(T* p) noexcept : wrapped_ptr_(p) {}

    // Deliberately implicit in order to support implicit upcast.
    template <typename U,
              typename Unused = std::enable_if_t<std::is_convertible_v<U*, T*> &&
                                                 !std::is_void_v<typename std::remove_cv<T>::type>>>
    // NOLINTNEXTLINE
    ANGLE_FORCE_INLINE constexpr raw_ptr(const raw_ptr<U, Traits>& ptr) noexcept
        : wrapped_ptr_(ptr.get()) {}

    // Deliberately implicit in order to support implicit upcast.
    template <typename U,
              typename Unused = std::enable_if_t<std::is_convertible_v<U*, T*> &&
                                                 !std::is_void_v<typename std::remove_cv<T>::type>>>
    // NOLINTNEXTLINE
    ANGLE_FORCE_INLINE constexpr raw_ptr(raw_ptr<U, Traits>&& ptr) noexcept
        : wrapped_ptr_(ptr.wrapped_ptr_) {
        // Contrary to T*, we do implement "zero on move". This avoids the behavior to diverge
        // depending on whether this implementation or PartitionAlloc's one is used.
        ptr.wrapped_ptr_ = nullptr;
    }

    ANGLE_FORCE_INLINE constexpr raw_ptr& operator=(std::nullptr_t) noexcept {
        wrapped_ptr_ = nullptr;
        return *this;
    }

    ANGLE_FORCE_INLINE constexpr raw_ptr& operator=(T* p) noexcept {
        wrapped_ptr_ = p;
        return *this;
    }

    // Upcast assignment
    template <typename U,
              typename Unused = std::enable_if_t<std::is_convertible_v<U*, T*> &&
                                                 !std::is_void_v<typename std::remove_cv<T>::type>>>
    ANGLE_FORCE_INLINE constexpr raw_ptr& operator=(const raw_ptr<U, Traits>& ptr) noexcept {
        wrapped_ptr_ = ptr.wrapped_ptr_;
        return *this;
    }

    template <typename U,
              typename Unused = std::enable_if_t<std::is_convertible_v<U*, T*> &&
                                                 !std::is_void_v<typename std::remove_cv<T>::type>>>
    ANGLE_FORCE_INLINE constexpr raw_ptr& operator=(raw_ptr<U, Traits>&& ptr) noexcept {
        wrapped_ptr_ = ptr.wrapped_ptr_;
        ptr.wrapped_ptr_ = nullptr;
        return *this;
    }

    ANGLE_FORCE_INLINE constexpr explicit operator bool() const {
        return static_cast<bool>(wrapped_ptr_);
    }

    template <typename U = T,
              typename Unused = std::enable_if_t<!std::is_void_v<typename std::remove_cv<U>::type>>>
    ANGLE_FORCE_INLINE constexpr U& operator*() const {
        return *wrapped_ptr_;
    }
    ANGLE_FORCE_INLINE constexpr T* operator->() const { return wrapped_ptr_; }

    // Deliberately implicit, because raw_ptr is supposed to resemble raw ptr.
    // NOLINTNEXTLINE
    ANGLE_FORCE_INLINE constexpr operator T*() const { return wrapped_ptr_; }

    template <typename U>
    ANGLE_FORCE_INLINE constexpr explicit operator U*() const {
        // This operator may be invoked from static_cast, meaning the types may not be implicitly
        // convertible, hence the need for static_cast here.
        return static_cast<U*>(wrapped_ptr_);
    }

    ANGLE_FORCE_INLINE constexpr raw_ptr& operator++() {
        wrapped_ptr_++;
        return *this;
    }
    ANGLE_FORCE_INLINE constexpr raw_ptr& operator--() {
        wrapped_ptr_--;
        return *this;
    }
    ANGLE_FORCE_INLINE constexpr raw_ptr operator++(int /* post_increment */) {
        return ++wrapped_ptr_;
    }
    ANGLE_FORCE_INLINE constexpr raw_ptr operator--(int /* post_decrement */) {
        return --wrapped_ptr_;
    }
    template <typename Z, typename = std::enable_if_t<partition_alloc::internal::is_offset_type<Z>>>
    ANGLE_FORCE_INLINE constexpr raw_ptr& operator+=(Z delta) {
        wrapped_ptr_ += delta;
        return *this;
    }
    template <typename Z, typename = std::enable_if_t<partition_alloc::internal::is_offset_type<Z>>>
    ANGLE_FORCE_INLINE constexpr raw_ptr& operator-=(Z delta) {
        wrapped_ptr_ -= delta;
        return *this;
    }

    template <
        typename Z,
        typename U = T,
        typename Unused = std::enable_if_t<!std::is_void_v<typename std::remove_cv<U>::type> &&
                                           partition_alloc::internal::is_offset_type<Z>>>
    U& operator[](Z delta) const {
        return ANGLE_UNSAFE_BUFFERS(wrapped_ptr_[delta]);
    }

    // Stop referencing the underlying pointer and free its memory. Compared to raw delete calls,
    // this avoids the raw_ptr to be temporarily dangling during the free operation, which will lead
    // to taking the slower path that involves quarantine.
    ANGLE_FORCE_INLINE constexpr void ClearAndDelete() noexcept { delete ExtractAsDangling(); }
    ANGLE_FORCE_INLINE constexpr void ClearAndDeleteArray() noexcept {
        delete[] ExtractAsDangling();
    }

    // Clear the underlying pointer and return a temporary raw_ptr instance allowed to dangle.
    ANGLE_FORCE_INLINE constexpr raw_ptr<T, Traits> ExtractAsDangling() noexcept {
        T* ptr = wrapped_ptr_;
        wrapped_ptr_ = nullptr;
        return raw_ptr(ptr);
    }

    // Comparison operators between raw_ptr and raw_ptr<U>/U*/std::nullptr_t.
    template <typename U, typename V, RawPtrTraits R1, RawPtrTraits R2>
    friend bool operator==(const raw_ptr<U, R1>& lhs, const raw_ptr<V, R2>& rhs);
    template <typename U, typename V, RawPtrTraits R1, RawPtrTraits R2>
    friend bool operator!=(const raw_ptr<U, R1>& lhs, const raw_ptr<V, R2>& rhs);
    template <typename U, typename V, RawPtrTraits R1, RawPtrTraits R2>
    friend bool operator<(const raw_ptr<U, R1>& lhs, const raw_ptr<V, R2>& rhs);
    template <typename U, typename V, RawPtrTraits R1, RawPtrTraits R2>
    friend bool operator>(const raw_ptr<U, R1>& lhs, const raw_ptr<V, R2>& rhs);
    template <typename U, typename V, RawPtrTraits R1, RawPtrTraits R2>
    friend bool operator<=(const raw_ptr<U, R1>& lhs, const raw_ptr<V, R2>& rhs);
    template <typename U, typename V, RawPtrTraits R1, RawPtrTraits R2>
    friend bool operator>=(const raw_ptr<U, R1>& lhs, const raw_ptr<V, R2>& rhs);

    // Comparisons with U*. These operators also handle the case where the RHS is T*.
    template <typename U>
    ANGLE_FORCE_INLINE friend bool operator==(const raw_ptr& lhs, U* rhs) {
        return lhs.wrapped_ptr_ == rhs;
    }
    template <typename U>
    ANGLE_FORCE_INLINE friend bool operator!=(const raw_ptr& lhs, U* rhs) {
        return !(lhs == rhs);
    }
    template <typename U>
    ANGLE_FORCE_INLINE friend bool operator==(U* lhs, const raw_ptr& rhs) {
        return rhs == lhs;  // Reverse order to call the operator above.
    }
    template <typename U>
    ANGLE_FORCE_INLINE friend bool operator!=(U* lhs, const raw_ptr& rhs) {
        return rhs != lhs;  // Reverse order to call the operator above.
    }
    template <typename U>
    ANGLE_FORCE_INLINE friend bool operator<(const raw_ptr& lhs, U* rhs) {
        return lhs.wrapped_ptr_ < rhs;
    }
    template <typename U>
    ANGLE_FORCE_INLINE friend bool operator<=(const raw_ptr& lhs, U* rhs) {
        return lhs.wrapped_ptr_ <= rhs;
    }
    template <typename U>
    ANGLE_FORCE_INLINE friend bool operator>(const raw_ptr& lhs, U* rhs) {
        return lhs.wrapped_ptr_ > rhs;
    }
    template <typename U>
    ANGLE_FORCE_INLINE friend bool operator>=(const raw_ptr& lhs, U* rhs) {
        return lhs.wrapped_ptr_ >= rhs;
    }
    template <typename U>
    ANGLE_FORCE_INLINE friend bool operator<(U* lhs, const raw_ptr& rhs) {
        return lhs < rhs.wrapped_ptr_;
    }
    template <typename U>
    ANGLE_FORCE_INLINE friend bool operator<=(U* lhs, const raw_ptr& rhs) {
        return lhs <= rhs.wrapped_ptr_;
    }
    template <typename U>
    ANGLE_FORCE_INLINE friend bool operator>(U* lhs, const raw_ptr& rhs) {
        return lhs > rhs.wrapped_ptr_;
    }
    template <typename U>
    ANGLE_FORCE_INLINE friend bool operator>=(U* lhs, const raw_ptr& rhs) {
        return lhs >= rhs.wrapped_ptr_;
    }

    // Comparisons with `std::nullptr_t`.
    ANGLE_FORCE_INLINE friend bool operator==(const raw_ptr& lhs, std::nullptr_t) { return !lhs; }
    ANGLE_FORCE_INLINE friend bool operator!=(const raw_ptr& lhs, std::nullptr_t) {
        return !!lhs;  // Use !! otherwise the costly implicit cast will be used.
    }
    ANGLE_FORCE_INLINE friend bool operator==(std::nullptr_t, const raw_ptr& rhs) { return !rhs; }
    ANGLE_FORCE_INLINE friend bool operator!=(std::nullptr_t, const raw_ptr& rhs) {
        return !!rhs;  // Use !! otherwise the costly implicit cast will be used.
    }

    ANGLE_FORCE_INLINE friend constexpr void swap(raw_ptr& lhs, raw_ptr& rhs) noexcept {
        std::swap(lhs.wrapped_ptr_, rhs.wrapped_ptr_);
    }

    // This getter is meant *only* for situations where the pointer is meant to be compared.
    ANGLE_FORCE_INLINE constexpr T* get() const { return wrapped_ptr_; }

  private:
    RAW_PTR_EXCLUSION T* wrapped_ptr_ = nullptr;

    template <typename U, RawPtrTraits R>
    friend class raw_ptr;
};

template <typename U, typename V, RawPtrTraits Traits1, RawPtrTraits Traits2>
ANGLE_FORCE_INLINE bool operator==(const raw_ptr<U, Traits1>& lhs, const raw_ptr<V, Traits2>& rhs) {
    return lhs.wrapped_ptr_ == rhs.wrapped_ptr_;
}

template <typename U, typename V, RawPtrTraits Traits1, RawPtrTraits Traits2>
ANGLE_FORCE_INLINE bool operator!=(const raw_ptr<U, Traits1>& lhs, const raw_ptr<V, Traits2>& rhs) {
    return !(lhs == rhs);
}

template <typename U, typename V, RawPtrTraits Traits1, RawPtrTraits Traits2>
ANGLE_FORCE_INLINE bool operator<(const raw_ptr<U, Traits1>& lhs, const raw_ptr<V, Traits2>& rhs) {
    return lhs.wrapped_ptr_ < rhs.wrapped_ptr_;
}

template <typename U, typename V, RawPtrTraits Traits1, RawPtrTraits Traits2>
ANGLE_FORCE_INLINE bool operator>(const raw_ptr<U, Traits1>& lhs, const raw_ptr<V, Traits2>& rhs) {
    return lhs.wrapped_ptr_ > rhs.wrapped_ptr_;
}

template <typename U, typename V, RawPtrTraits Traits1, RawPtrTraits Traits2>
ANGLE_FORCE_INLINE bool operator<=(const raw_ptr<U, Traits1>& lhs, const raw_ptr<V, Traits2>& rhs) {
    return lhs.wrapped_ptr_ <= rhs.wrapped_ptr_;
}

template <typename U, typename V, RawPtrTraits Traits1, RawPtrTraits Traits2>
ANGLE_FORCE_INLINE bool operator>=(const raw_ptr<U, Traits1>& lhs, const raw_ptr<V, Traits2>& rhs) {
    return lhs.wrapped_ptr_ >= rhs.wrapped_ptr_;
}

}  // namespace partition_alloc::internal

using partition_alloc::internal::raw_ptr;
using partition_alloc::internal::RawPtrTraits;
constexpr RawPtrTraits DisableDanglingPtrDetection = 0;
constexpr RawPtrTraits DanglingUntriaged = 0;
constexpr RawPtrTraits LeakedDanglingUntriaged = 0;
constexpr RawPtrTraits AllowPtrArithmetic = 0;

namespace std {

// Override so set/map lookups do not create extra raw_ptr.
template <typename T, RawPtrTraits Traits>
struct less<raw_ptr<T, Traits>> {
    using is_transparent = void;

    bool operator()(const raw_ptr<T, Traits>& lhs, const raw_ptr<T, Traits>& rhs) const {
        return lhs < rhs;
    }
    bool operator()(T* lhs, const raw_ptr<T, Traits>& rhs) const { return lhs < rhs; }
    bool operator()(const raw_ptr<T, Traits>& lhs, T* rhs) const { return lhs < rhs; }
};

template <typename T, RawPtrTraits Traits>
struct hash<raw_ptr<T, Traits>> {
    typedef raw_ptr<T, Traits> argument_type;
    typedef std::size_t result_type;
    result_type operator()(argument_type const& ptr) const { return hash<T*>()(ptr.get()); }
};

// Define for cases where raw_ptr<T> holds a pointer to an array of type T.
template <typename T, RawPtrTraits Traits>
struct iterator_traits<raw_ptr<T, Traits>> {
    using difference_type = ptrdiff_t;
    using value_type = std::remove_cv_t<T>;
    using pointer = T*;
    using reference = T&;
    using iterator_category = std::random_access_iterator_tag;
};

// Specialize std::pointer_traits.
template <typename T, RawPtrTraits Traits>
struct pointer_traits<raw_ptr<T, Traits>> {
    using pointer = raw_ptr<T, Traits>;
    using element_type = T;
    using difference_type = ptrdiff_t;

    template <typename U>
    using rebind = ::raw_ptr<U, Traits>;

    static constexpr pointer pointer_to(element_type& r) noexcept { return pointer(&r); }
    static constexpr element_type* to_address(pointer p) noexcept { return p.get(); }
};

}  // namespace std

#endif  // ANGLE_PARTITION_ALLOC_PARTITION_ALLOC_POINTERS_RAW_PTR_H_
