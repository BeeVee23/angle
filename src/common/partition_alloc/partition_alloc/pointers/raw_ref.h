// Copyright 2026 The ANGLE Project Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef ANGLE_PARTITION_ALLOC_PARTITION_ALLOC_POINTERS_RAW_REF_H_
#define ANGLE_PARTITION_ALLOC_PARTITION_ALLOC_POINTERS_RAW_REF_H_

// `raw_ref<T>` is a non-owning smart pointer that has improved memory-safety over raw reference.
// See the documentation for details:
// https://source.chromium.org/chromium/chromium/src/+/main:base/memory/raw_ptr.md
//
// Here, ANGLE provides a "no-op" implementation, because partition_alloc dependency is missing.

#include <functional>
#include <type_traits>
#include <utility>

#include "partition_alloc/pointers/raw_ptr.h"

namespace partition_alloc::internal {

template <class T, RawPtrTraits Traits>
class raw_ref;

template <class T>
struct is_raw_ref : std::false_type {};

template <class T, RawPtrTraits Traits>
struct is_raw_ref<raw_ref<T, Traits>> : std::true_type {};

template <class T>
constexpr inline bool is_raw_ref_v = is_raw_ref<T>::value;

// A smart pointer for a pointer which can not be null, and which provides Use-after-Free protection
// in the same ways as raw_ptr. This class acts like a combination of std::reference_wrapper and
// raw_ptr.
template <class T, RawPtrTraits Traits = 0>
class ANGLE_TRIVIAL_ABI ANGLE_GSL_POINTER raw_ref {
  public:
    // Construct a raw_ref from a pointer, which must not be null.
    ANGLE_FORCE_INLINE constexpr static raw_ref from_ptr(T* ptr) noexcept { return raw_ref(*ptr); }

    // Construct a raw_ref from a reference.
    ANGLE_FORCE_INLINE constexpr explicit raw_ref(T& p) noexcept : inner_(std::addressof(p)) {}

    // Assign a new reference to the raw_ref, replacing the existing reference.
    ANGLE_FORCE_INLINE constexpr raw_ref& operator=(T& p) noexcept {
        inner_.operator=(&p);
        return *this;
    }

    // Disallow holding references to temporaries.
    explicit raw_ref(const T&& p) = delete;
    raw_ref& operator=(const T&& p) = delete;

    ANGLE_FORCE_INLINE constexpr raw_ref(const raw_ref& p) noexcept : inner_(p.inner_) {}

    ANGLE_FORCE_INLINE constexpr raw_ref(raw_ref&& p) noexcept : inner_(std::move(p.inner_)) {
        p.inner_ = nullptr;
    }

    ANGLE_FORCE_INLINE constexpr raw_ref& operator=(const raw_ref& p) noexcept {
        inner_.operator=(p.inner_);
        return *this;
    }

    ANGLE_FORCE_INLINE constexpr raw_ref& operator=(raw_ref&& p) noexcept {
        inner_.operator=(std::move(p.inner_));
        p.inner_ = nullptr;
        return *this;
    }

    // Deliberately implicit in order to support implicit upcast.
    template <class U,
              RawPtrTraits PassedTraits,
              class = std::enable_if_t<std::is_convertible_v<U&, T&>>>
    // NOLINTNEXTLINE
    ANGLE_FORCE_INLINE constexpr raw_ref(const raw_ref<U, PassedTraits>& p) noexcept
        : inner_(p.inner_) {}
    // Deliberately implicit in order to support implicit upcast.
    template <class U,
              RawPtrTraits PassedTraits,
              class = std::enable_if_t<std::is_convertible_v<U&, T&>>>
    // NOLINTNEXTLINE
    ANGLE_FORCE_INLINE constexpr raw_ref(raw_ref<U, PassedTraits>&& p) noexcept
        : inner_(std::move(p.inner_)) {
        p.inner_ = nullptr;
    }

    // Upcast assignment
    template <class U,
              RawPtrTraits PassedTraits,
              class = std::enable_if_t<std::is_convertible_v<U&, T&>>>
    ANGLE_FORCE_INLINE constexpr raw_ref& operator=(const raw_ref<U, PassedTraits>& p) noexcept {
        inner_.operator=(p.inner_);
        return *this;
    }
    template <class U,
              RawPtrTraits PassedTraits,
              class = std::enable_if_t<std::is_convertible_v<U&, T&>>>
    ANGLE_FORCE_INLINE constexpr raw_ref& operator=(raw_ref<U, PassedTraits>&& p) noexcept {
        inner_.operator=(std::move(p.inner_));
        p.inner_ = nullptr;
        return *this;
    }

    ANGLE_FORCE_INLINE constexpr T& operator*() const { return inner_.operator*(); }
    ANGLE_FORCE_INLINE constexpr T& get() const { return *inner_.get(); }
    ANGLE_FORCE_INLINE constexpr T* operator->() const {
        return inner_.operator->();
    }

    ANGLE_FORCE_INLINE friend constexpr void swap(raw_ref& lhs, raw_ref& rhs) noexcept {
        swap(lhs.inner_, rhs.inner_);
    }

    template <typename U, typename V, RawPtrTraits Traits1, RawPtrTraits Traits2>
    friend bool operator==(const raw_ref<U, Traits1>& lhs, const raw_ref<V, Traits2>& rhs);
    template <typename U, typename V, RawPtrTraits Traits1, RawPtrTraits Traits2>
    friend bool operator!=(const raw_ref<U, Traits1>& lhs, const raw_ref<V, Traits2>& rhs);
    template <typename U, typename V, RawPtrTraits Traits1, RawPtrTraits Traits2>
    friend bool operator<(const raw_ref<U, Traits1>& lhs, const raw_ref<V, Traits2>& rhs);
    template <typename U, typename V, RawPtrTraits Traits1, RawPtrTraits Traits2>
    friend bool operator>(const raw_ref<U, Traits1>& lhs, const raw_ref<V, Traits2>& rhs);
    template <typename U, typename V, RawPtrTraits Traits1, RawPtrTraits Traits2>
    friend bool operator<=(const raw_ref<U, Traits1>& lhs, const raw_ref<V, Traits2>& rhs);
    template <typename U, typename V, RawPtrTraits Traits1, RawPtrTraits Traits2>
    friend bool operator>=(const raw_ref<U, Traits1>& lhs, const raw_ref<V, Traits2>& rhs);

    template <class U, class = std::enable_if_t<!internal::is_raw_ref_v<U>, void>>
    ANGLE_FORCE_INLINE friend bool operator==(const raw_ref& lhs, const U& rhs) {
        return lhs.inner_ == &rhs;
    }
    template <class U, class = std::enable_if_t<!internal::is_raw_ref_v<U>, void>>
    ANGLE_FORCE_INLINE friend bool operator!=(const raw_ref& lhs, const U& rhs) {
        return lhs.inner_ != &rhs;
    }
    template <class U, class = std::enable_if_t<!internal::is_raw_ref_v<U>, void>>
    ANGLE_FORCE_INLINE friend bool operator<(const raw_ref& lhs, const U& rhs) {
        return lhs.inner_ < &rhs;
    }
    template <class U, class = std::enable_if_t<!internal::is_raw_ref_v<U>, void>>
    ANGLE_FORCE_INLINE friend bool operator>(const raw_ref& lhs, const U& rhs) {
        return lhs.inner_ > &rhs;
    }
    template <class U, class = std::enable_if_t<!internal::is_raw_ref_v<U>, void>>
    ANGLE_FORCE_INLINE friend bool operator<=(const raw_ref& lhs, const U& rhs) {
        return lhs.inner_ <= &rhs;
    }
    template <class U, class = std::enable_if_t<!internal::is_raw_ref_v<U>, void>>
    ANGLE_FORCE_INLINE friend bool operator>=(const raw_ref& lhs, const U& rhs) {
        return lhs.inner_ >= &rhs;
    }

    template <class U, class = std::enable_if_t<!internal::is_raw_ref_v<U>, void>>
    ANGLE_FORCE_INLINE friend bool operator==(const U& lhs, const raw_ref& rhs) {
        return &lhs == rhs.inner_;
    }
    template <class U, class = std::enable_if_t<!internal::is_raw_ref_v<U>, void>>
    ANGLE_FORCE_INLINE friend bool operator!=(const U& lhs, const raw_ref& rhs) {
        return &lhs != rhs.inner_;
    }
    template <class U, class = std::enable_if_t<!internal::is_raw_ref_v<U>, void>>
    ANGLE_FORCE_INLINE friend bool operator<(const U& lhs, const raw_ref& rhs) {
        return &lhs < rhs.inner_;
    }
    template <class U, class = std::enable_if_t<!internal::is_raw_ref_v<U>, void>>
    ANGLE_FORCE_INLINE friend bool operator>(const U& lhs, const raw_ref& rhs) {
        return &lhs > rhs.inner_;
    }
    template <class U, class = std::enable_if_t<!internal::is_raw_ref_v<U>, void>>
    ANGLE_FORCE_INLINE friend bool operator<=(const U& lhs, const raw_ref& rhs) {
        return &lhs <= rhs.inner_;
    }
    template <class U, class = std::enable_if_t<!internal::is_raw_ref_v<U>, void>>
    ANGLE_FORCE_INLINE friend bool operator>=(const U& lhs, const raw_ref& rhs) {
        return &lhs >= rhs.inner_;
    }

  private:
    template <class U, RawPtrTraits R>
    friend class raw_ref;

    raw_ptr<T, Traits> inner_;
};

template <typename U, typename V, RawPtrTraits Traits1, RawPtrTraits Traits2>
ANGLE_FORCE_INLINE bool operator==(const raw_ref<U, Traits1>& lhs, const raw_ref<V, Traits2>& rhs) {
    return lhs.inner_ == rhs.inner_;
}
template <typename U, typename V, RawPtrTraits Traits1, RawPtrTraits Traits2>
ANGLE_FORCE_INLINE bool operator!=(const raw_ref<U, Traits1>& lhs, const raw_ref<V, Traits2>& rhs) {
    return lhs.inner_ != rhs.inner_;
}
template <typename U, typename V, RawPtrTraits Traits1, RawPtrTraits Traits2>
ANGLE_FORCE_INLINE bool operator<(const raw_ref<U, Traits1>& lhs, const raw_ref<V, Traits2>& rhs) {
    return lhs.inner_ < rhs.inner_;
}
template <typename U, typename V, RawPtrTraits Traits1, RawPtrTraits Traits2>
ANGLE_FORCE_INLINE bool operator>(const raw_ref<U, Traits1>& lhs, const raw_ref<V, Traits2>& rhs) {
    return lhs.inner_ > rhs.inner_;
}
template <typename U, typename V, RawPtrTraits Traits1, RawPtrTraits Traits2>
ANGLE_FORCE_INLINE bool operator<=(const raw_ref<U, Traits1>& lhs, const raw_ref<V, Traits2>& rhs) {
    return lhs.inner_ <= rhs.inner_;
}
template <typename U, typename V, RawPtrTraits Traits1, RawPtrTraits Traits2>
ANGLE_FORCE_INLINE bool operator>=(const raw_ref<U, Traits1>& lhs, const raw_ref<V, Traits2>& rhs) {
    return lhs.inner_ >= rhs.inner_;
}

// CTAD deduction guide.
template <class T>
raw_ref(T&) -> raw_ref<T>;
template <class T>
raw_ref(const T&) -> raw_ref<const T>;

}  // namespace partition_alloc::internal

using partition_alloc::internal::raw_ref;

namespace std {

// Override so set/map lookups do not create extra raw_ref.
template <typename T, RawPtrTraits Traits>
struct less<raw_ref<T, Traits>> {
    using is_transparent = void;

    bool operator()(const raw_ref<T, Traits>& lhs, const raw_ref<T, Traits>& rhs) const {
        return lhs < rhs;
    }
    bool operator()(T& lhs, const raw_ref<T, Traits>& rhs) const { return lhs < rhs; }
    bool operator()(const raw_ref<T, Traits>& lhs, T& rhs) const { return lhs < rhs; }
};

// Specialize std::pointer_traits.
template <typename T, ::RawPtrTraits Traits>
struct pointer_traits<::raw_ref<T, Traits>> {
    using pointer = ::raw_ref<T, Traits>;
    using element_type = T;
    using difference_type = ptrdiff_t;

    template <typename U>
    using rebind = ::raw_ref<U, Traits>;

    static constexpr pointer pointer_to(element_type& r) noexcept { return pointer(r); }

    static constexpr element_type* to_address(pointer p) noexcept {
        return &(p.get());
    }
};

}  // namespace std

#endif  // ANGLE_PARTITION_ALLOC_PARTITION_ALLOC_POINTERS_RAW_REF_H_
