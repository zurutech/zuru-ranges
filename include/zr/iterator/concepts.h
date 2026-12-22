// Copyright (c) 2025-2026 Zuru Tech Italy S.r.l.
// SPDX-License-Identifier: Apache-2.0
#pragma once

#include "zr/config.h"

#include <concepts>
#include <cstddef>
#include <iterator>
#include <tuple>
#include <type_traits>
#include <utility>
#include <version>

/**
 * @file concepts.h
 *
 * @brief [iterator.concepts] and [iterator.traits], relaxed where Unreal iterators require it.
 */

ZR_BEGIN_NAMESPACE

namespace detail {

// [iterator.synopsis] exposition-only with-reference / can-reference.
template <class T> using with_reference = T&;

template <class T>
concept can_reference = requires { typename with_reference<T>; };

template <typename T>
concept noexcept_movable = std::is_nothrow_move_constructible_v<T> && std::is_nothrow_move_assignable_v<T>;

// [range.utility.helpers] different-from (also used by [const.iterators])
template <class T, class U>
concept different_from = !std::same_as<std::remove_cvref_t<T>, std::remove_cvref_t<U>>;

// [iterator.concept.winc] is-integer-like: no integer-class types, so the integral types
// other than bool.
template <class T>
concept is_integer_like = std::integral<T> && !std::same_as<std::remove_cv_t<T>, bool>;

template <class T>
concept is_signed_integer_like = is_integer_like<T> && std::signed_integral<T>;

// [ranges.syn] to-unsigned-like, make-unsigned-like-t, make-signed-like-t.
template <class T> using make_unsigned_like_t = std::make_unsigned_t<T>;
template <class T> using make_signed_like_t = std::make_signed_t<T>;
template <is_integer_like T> constexpr auto to_unsigned_like(T value) noexcept { return static_cast<make_unsigned_like_t<T>>(value); }

// [concept.booleantestable]
template <class T>
concept boolean_testable_impl = std::convertible_to<T, bool>;

template <class T>
concept boolean_testable = boolean_testable_impl<T> && requires(T&& t) {
    { !std::forward<T>(t) } -> boolean_testable_impl;
};

// [iterator.synopsis] exposition-only dereferenceable
template <class T>
concept dereferenceable = requires(T& t) {
    { *t } -> can_reference;
};

// `*i` of a const iterator.
// DEVIATION: through a copy when *i is invalid on a const iterator (TStridedView's operator*
// is non-const); the reference designates the element, not the copy.
// Named concepts throughout, not requires-expressions in `if constexpr`: MSVC < 19.44 evaluates
// those to false.
template <class I>
concept const_dereferenceable = requires(const I& it) { *it; };

template <class I> constexpr bool nothrow_deref() {
    if constexpr (const_dereferenceable<I>) {
        return noexcept(*std::declval<const I&>());
    } else {
        return std::is_nothrow_copy_constructible_v<I> && noexcept(*std::declval<I&>());
    }
}

template <dereferenceable I> constexpr decltype(auto) deref(const I& it) noexcept(nothrow_deref<I>()) {
    if constexpr (const_dereferenceable<I>) {
        return *it;
    } else {
        I copy(it);
        return *copy;
    }
}

// [iterator.concept.winc]
// DEVIATION: `++t` need not yield T& (TSparseArray's yields its base, TChunkedArray's void).
template <class T>
concept prefix_incrementable = requires(T t) { ++t; };

// Non-standard: true for an iterator whose `--` is declared but ill-formed once instantiated, so
// that no expression check can see it (UE's TIteratorAdapter over a base without Decrement:
// TDeque's iterator). Specialized in unreal/ue_range_traits.h.
template <class I> inline constexpr bool decrement_disabled = false;

template <class T>
concept prefix_decrementable = !decrement_disabled<std::remove_cv_t<T>> && requires(T t) {
    { --t } -> std::same_as<T&>;
};

// std::move_iterator declares `--` for every I.
template <class I> inline constexpr bool decrement_disabled<std::move_iterator<I>> = !prefix_decrementable<I>;

} // namespace detail

// [iterator.concept.iterator]
// DEVIATION: dereferenceable and prefix_incrementable only; no weakly_incrementable (Unreal
// iterators are not assignable and have no difference_type).
template <class T>
concept input_or_output_iterator = detail::dereferenceable<T> && detail::prefix_incrementable<T>;

namespace detail {

template <class T> using const_ref = std::remove_reference_t<T>&;

// DEVIATION: replaces weakly-equality-comparable-with ([concept.equalitycomparable]) in
// sentinel_for: TCheckedPointerIterator (TArray, TArrayView, FString, TSortedMap with
// TARRAY_RANGED_FOR_CHECKS) has only `!=` before UE 5.7.
template <class Sentinel, class Iter>
concept weakly_inequality_testable_with = requires(const_ref<Sentinel> s, const_ref<Iter> i) {
    { s != i } -> std::convertible_to<bool>;
    { i != s } -> std::convertible_to<bool>;
};

// [concept.equalitycomparable] weakly-equality-comparable-with, relaxed: `==` or `!=`.
template <class T, class U>
concept relaxed_equality_comparable_with = requires(const_ref<T> t, const_ref<U> u) {
    { t == u } -> boolean_testable;
} || weakly_inequality_testable_with<T, U>;

template <class T>
concept relaxed_equality_comparable = relaxed_equality_comparable_with<T, T>;

// `bool(t == u)`.
// DEVIATION: `!(t != u) && !(u != t)` when `t == u` is ill-formed (Unreal iterators through
// UE 5.6, see weakly_inequality_testable_with). Both orders: [concept.equalitycomparable]
// requires `!=` to be symmetric, and TChunkedArray's is `Count < Rhs.Count` (only ranged-for's
// `it != end` is meant to compile; `end != it` is always false), so either order alone answers
// `end == it` wrongly. Every view's iterator/sentinel `==` routes through here.
template <class T, class U>
    requires requires(const T& t, const U& u) { bool(t == u); }
constexpr bool iter_equal(const T& t, const U& u) noexcept(noexcept(bool(t == u))) {
    return bool(t == u);
}

template <class T, class U>
    requires weakly_inequality_testable_with<T, U> && (!requires(const T& t, const U& u) { bool(t == u); })
constexpr bool iter_equal(const T& t, const U& u) noexcept(noexcept(bool(t != u)) && noexcept(bool(u != t))) {
    return !bool(t != u) && !bool(u != t);
}

} // namespace detail

// [iterator.concept.sentinel]
// DEVIATION: no semiregular<S>, `!=` for `==` (see above). Uniform for std and Unreal
// iterators, so zip/concat over both compose.
template <class Sentinel, class Iter>
concept sentinel_for = input_or_output_iterator<Iter> && detail::weakly_inequality_testable_with<Sentinel, Iter>;

// [iterator.traits] iter_reference_t.
template <detail::dereferenceable T> using iter_reference_t = decltype(*std::declval<T&>());

namespace detail {

// Non-standard: the value type of a proxy reference type that is its own value type otherwise
// (UE's FBitReference and FConstBitReference: bool, as vector<bool>'s). Specialized in
// unreal/ue_range_traits.h.
template <class Reference> struct proxy_value {
    using type = Reference;
};

// Non-standard: true for a readable iterator that the std concepts take for an output iterator
// (std::input_or_output_iterator, no value_type: not std::indirectly_readable, and
// iterator_traits synthesizes output_iterator_tag). UE 5.8's TArray checked iterator; specialized
// in unreal/ue_range_traits.h. std's own output iterators have the same shape, so this cannot
// be a concept.
template <class I> struct readable_output_shaped : std::false_type {};

template <class T> struct iter_value {
    using type = typename proxy_value<std::remove_cvref_t<iter_reference_t<T>>>::type;
};

template <class T>
    requires requires { typename std::iter_value_t<T>; }
struct iter_value<T> {
    using type = std::iter_value_t<T>;
};

} // namespace detail

// [readable.traits] iter_value_t.
// DEVIATION: remove_cvref_t<iter_reference_t<T>>, or its proxy_value, when std::iter_value_t<T>
// is ill-formed (Unreal iterators declare no value_type).
template <class T> using iter_value_t = typename detail::iter_value<std::remove_cvref_t<T>>::type;

namespace detail {

// DEVIATION: std::ptrdiff_t when std::iter_difference_t<T> is ill-formed (Unreal iterators
// have no difference_type). Not the container's SizeType: TArray's Shipping iterator is a T*,
// whose difference type is ptrdiff_t, so the type is the same in both configurations.
template <class T> struct iter_difference {
    using type = std::ptrdiff_t;
};

template <class T>
    requires requires { typename std::iter_difference_t<T>; }
struct iter_difference<T> {
    using type = std::iter_difference_t<T>;
};

} // namespace detail

// [incrementable.traits] iter_difference_t.
template <class T> using iter_difference_t = typename detail::iter_difference<T>::type;

// [iterator.concept.sizedsentinel]
// DEVIATION: also `s - i` and `i - s` of type iter_difference_t<I> for an iterator that is not a
// std::input_or_output_iterator (detail::relaxed_counted_iterator against default_sentinel_t).
template <class S, class I>
concept sized_sentinel_for =
    sentinel_for<S, I> &&
    (std::sized_sentinel_for<S, I> ||
     (!std::input_or_output_iterator<I> && !std::disable_sized_sentinel_for<std::remove_cv_t<S>, std::remove_cv_t<I>> &&
      requires(const I& i, const S& s) {
          { s - i } -> std::same_as<iter_difference_t<I>>;
          { i - s } -> std::same_as<iter_difference_t<I>>;
      }));

// [iterator.synopsis] iter_rvalue_reference_t. ranges::iter_move needs no indirectly_readable.
template <detail::dereferenceable T> using iter_rvalue_reference_t = decltype(std::ranges::iter_move(std::declval<T&>()));

namespace detail {

// ranges::iter_move(it) of a const iterator. Not named iter_move: see relaxed_iter_swap.
// DEVIATION: through a copy when *it is invalid on a const iterator (TStridedView, see deref).
template <class I>
concept const_iter_movable = requires(const I& it) { std::ranges::iter_move(it); };

template <class I> constexpr bool nothrow_relaxed_iter_move() {
    if constexpr (const_iter_movable<I>) {
        return noexcept(std::ranges::iter_move(std::declval<const I&>()));
    } else {
        return std::is_nothrow_copy_constructible_v<I> && noexcept(std::ranges::iter_move(std::declval<I&>()));
    }
}

template <dereferenceable I> constexpr decltype(auto) relaxed_iter_move(const I& it) noexcept(nothrow_relaxed_iter_move<I>()) {
    if constexpr (const_iter_movable<I>) {
        return std::ranges::iter_move(it);
    } else {
        I copy(it);
        return std::ranges::iter_move(copy);
    }
}

} // namespace detail

namespace detail {

template <class T> inline constexpr bool is_tuple_or_pair = false;
template <class... Ts> inline constexpr bool is_tuple_or_pair<std::tuple<Ts...>> = true;
template <class A, class B> inline constexpr bool is_tuple_or_pair<std::pair<A, B>> = true;

// C++20 std::tuple and std::pair have no basic_common_reference (P2321R2, C++23).
#if defined(__cpp_lib_ranges_zip)
template <class A, class B> inline constexpr bool cxx20_tuple_pair = false;
#else
template <class A, class B>
inline constexpr bool cxx20_tuple_pair = is_tuple_or_pair<std::remove_cvref_t<A>> && is_tuple_or_pair<std::remove_cvref_t<B>>;
#endif

// [concept.commonref] common_reference_with.
// DEVIATION (toolchain): true for two tuples or pairs in C++20, where std::tuple lacks the
// basic_common_reference that makes the views' tuple-of-references proxies readable.
template <class A, class B>
concept relaxed_common_reference_with = std::common_reference_with<A, B> || cxx20_tuple_pair<A, B>;

template <class I>
concept declares_input_iterator_concept = requires {
    typename I::iterator_concept;
    requires std::derived_from<typename I::iterator_concept, std::input_iterator_tag>;
};

template <class I>
concept declares_forward_iterator_concept = requires {
    typename I::iterator_concept;
    requires std::derived_from<typename I::iterator_concept, std::forward_iterator_tag>;
};

template <class I>
concept declares_bidirectional_iterator_concept = requires {
    typename I::iterator_concept;
    requires std::derived_from<typename I::iterator_concept, std::bidirectional_iterator_tag>;
};

// A std::move_iterator or std::counted_iterator over a forward_iterator, bidirectional_iterator:
// specialized after those concepts. The iterator_concept of the two follows the std concepts of
// the adapted iterator, and move_iterator's is input_iterator_tag before P2520R0.
template <class I> struct adapts_forward_iterator : std::false_type {};
template <class I> struct adapts_bidirectional_iterator : std::false_type {};

} // namespace detail

// [iterator.concept.input]
// DEVIATION: also an iterator that is not a std::input_or_output_iterator (Unreal), a
// readable_output_shaped one (UE 5.8's TArray checked iterator), and, in C++20, a
// std::input_or_output_iterator with an input iterator_concept, a value type and a tuple or pair
// reference (a view's proxy; see relaxed_common_reference_with).
template <class I>
concept input_iterator =
    input_or_output_iterator<I> &&
    (std::input_iterator<I> || !std::input_or_output_iterator<I> || detail::readable_output_shaped<I>::value ||
     (detail::declares_input_iterator_concept<I> && requires { typename std::iter_value_t<I>; } &&
      detail::cxx20_tuple_pair<iter_reference_t<I>, std::iter_value_t<I>>));

// [iterator.concept.forward]
// DEVIATION: also a copy-constructible input_iterator with `==` or `!=` that is not a
// std::input_or_output_iterator (Unreal: multi-pass, no category), is readable_output_shaped,
// declares a forward iterator_concept (a view's iterator over an Unreal base, a C++20 tuple
// proxy), or is a std::move_iterator or std::counted_iterator over a forward_iterator.
template <class I>
concept forward_iterator =
    input_iterator<I> && std::copy_constructible<I> && detail::relaxed_equality_comparable<I> &&
    (std::forward_iterator<I> || !std::input_or_output_iterator<I> || detail::readable_output_shaped<I>::value ||
     detail::declares_forward_iterator_concept<I> || detail::adapts_forward_iterator<I>::value);

// [iterator.concept.bidir]
// DEVIATION: also a forward_iterator with a prefix `--` that is not a
// std::input_or_output_iterator, is readable_output_shaped, declares a bidirectional
// iterator_concept, or is a std::move_iterator over a bidirectional_iterator.
template <class I>
concept bidirectional_iterator =
    forward_iterator<I> && detail::prefix_decrementable<I> &&
    (std::bidirectional_iterator<I> || !std::input_or_output_iterator<I> || detail::readable_output_shaped<I>::value ||
     detail::declares_bidirectional_iterator_concept<I> || detail::adapts_bidirectional_iterator<I>::value);

namespace detail {

template <class I> struct adapts_forward_iterator<std::move_iterator<I>> : std::bool_constant<forward_iterator<I>> {};
template <std::input_or_output_iterator I>
struct adapts_forward_iterator<std::counted_iterator<I>> : std::bool_constant<forward_iterator<I>> {};
// std::counted_iterator has `--` only over a std::bidirectional_iterator.
template <class I> struct adapts_bidirectional_iterator<std::move_iterator<I>> : std::bool_constant<bidirectional_iterator<I>> {};

} // namespace detail

// [iterator.synopsis] iter_common_reference_t.
template <detail::dereferenceable T> using iter_common_reference_t = std::common_reference_t<iter_reference_t<T>, iter_value_t<T>&>;

namespace detail {

// [alg.req.ind.swap] indirectly_swappable.
// DEVIATION: or ranges::swap(*a, *b) valid: indirectly_swappable requires indirectly_readable,
// which Unreal iterators do not model.
template <class I1, class I2 = I1>
concept swappable_iters =
    std::indirectly_swappable<I1, I2> || requires(const I1& a, const I2& b) { std::ranges::swap(*a, *b); };

// noexcept of the branch relaxed_iter_swap takes.
template <class I1, class I2> constexpr bool nothrow_swappable_iters() {
    if constexpr (std::indirectly_swappable<I1, I2>) {
        return std::is_nothrow_invocable_v<decltype(std::ranges::iter_swap), const I1&, const I2&>;
    } else {
        return noexcept(std::ranges::swap(*std::declval<const I1&>(), *std::declval<const I2&>()));
    }
}

// Not named iter_swap: relaxed_counted_iterator and relaxed_move_iterator are members of this
// namespace, so it is in their ADL set, and an iter_swap here would be a candidate of
// std::ranges::iter_swap whose constraint depends on itself.
template <class I1, class I2>
    requires swappable_iters<I1, I2>
constexpr void relaxed_iter_swap(const I1& lhs, const I2& rhs) noexcept(nothrow_swappable_iters<I1, I2>()) {
    if constexpr (std::indirectly_swappable<I1, I2>) {
        std::ranges::iter_swap(lhs, rhs);
    } else {
        std::ranges::swap(*lhs, *rhs);
    }
}

} // namespace detail

ZR_END_NAMESPACE
