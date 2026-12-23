// Copyright (c) 2025-2026 Zuru Tech Italy S.r.l.
// SPDX-License-Identifier: Apache-2.0
#pragma once

#include "zr/config.h"
#include "zr/iterator/concepts.h"

#include <concepts>
#include <functional>
#include <iterator>
#include <type_traits>
#include <utility>

/**
 * @file indirect_requirements.h
 *
 * @brief [projected], [indirectcallable], [alg.req]: the indirect callable and common algorithm
 *        requirements, relaxed for Unreal iterators.
 */

ZR_BEGIN_NAMESPACE

namespace detail {

// [indirectcallable.traits] indirect-value-t (P2609R3): iter_value_t<T>&, or
// invoke_result_t<Proj&, indirect-value-t<I>> if T names projected<I, Proj> (specialized after
// projected).
template <class T> struct indirect_value {
    using type = iter_value_t<T>&;
};

template <class T> using indirect_value_t = typename indirect_value<T>::type;

} // namespace detail

// [indirectcallable.indirectinvocable]
// DEVIATION (the three concepts): dereferenceable<I> for indirectly_readable<I>: Unreal
// iterators have no value_type (iter_value_t is zr's).
// DEVIATION (indirectly_regular_unary_invocable): common_reference_with is
// relaxed_common_reference_with (C++20 tuple proxies).
template <class F, class I>
concept indirectly_regular_unary_invocable =
    detail::dereferenceable<I> && std::copy_constructible<F> && std::regular_invocable<F&, detail::indirect_value_t<I>> &&
    std::regular_invocable<F&, iter_reference_t<I>> &&
    detail::relaxed_common_reference_with<std::invoke_result_t<F&, detail::indirect_value_t<I>>, std::invoke_result_t<F&, iter_reference_t<I>>>;

template <class F, class I>
concept indirect_unary_predicate = detail::dereferenceable<I> && std::copy_constructible<F> &&
                                   std::predicate<F&, detail::indirect_value_t<I>> && std::predicate<F&, iter_reference_t<I>>;

template <class F, class I1, class I2>
concept indirect_binary_predicate =
    detail::dereferenceable<I1> && detail::dereferenceable<I2> && std::copy_constructible<F> &&
    std::predicate<F&, detail::indirect_value_t<I1>, detail::indirect_value_t<I2>> &&
    std::predicate<F&, detail::indirect_value_t<I1>, iter_reference_t<I2>> &&
    std::predicate<F&, iter_reference_t<I1>, detail::indirect_value_t<I2>> && std::predicate<F&, iter_reference_t<I1>, iter_reference_t<I2>>;

namespace detail {

// [projected] projected-impl (P2538R1): I and Proj are not associated entities of type. Its
// operator* is not defined.
template <class I, class Proj> struct projected_impl {
    struct type {
        using value_type = std::remove_cvref_t<std::invoke_result_t<Proj&, iter_reference_t<I>>>;
        std::invoke_result_t<Proj&, iter_reference_t<I>> operator*() const;

        // Not in the draft: the arguments of projected, for indirect_value.
        using projected_iterator = I;
        using projected_projection = Proj;
    };
};

template <std::weakly_incrementable I, class Proj> struct projected_impl<I, Proj> {
    struct type {
        using value_type = std::remove_cvref_t<std::invoke_result_t<Proj&, iter_reference_t<I>>>;
        using difference_type = iter_difference_t<I>;
        std::invoke_result_t<Proj&, iter_reference_t<I>> operator*() const;

        using projected_iterator = I;
        using projected_projection = Proj;
    };
};

} // namespace detail

// [projected]
// DEVIATION: dereferenceable<I> for indirectly_readable<I>, as above.
template <detail::dereferenceable I, indirectly_regular_unary_invocable<I> Proj>
using projected = typename detail::projected_impl<I, Proj>::type;

namespace detail {

// A class that inherits or declares the two member types is not a projected.
template <class T>
    requires std::same_as<T, projected<typename T::projected_iterator, typename T::projected_projection>>
struct indirect_value<T> {
    using type = std::invoke_result_t<typename T::projected_projection&, indirect_value_t<typename T::projected_iterator>>;
};

} // namespace detail

// [iterator.synopsis] projected_value_t (P2248R8).
// DEVIATION: as projected.
template <detail::dereferenceable I, indirectly_regular_unary_invocable<I> Proj>
using projected_value_t = std::remove_cvref_t<std::invoke_result_t<Proj&, iter_value_t<I>&>>;

// [alg.req.ind.swap]
// DEVIATION: or ranges::swap(*a, *b) valid: std::indirectly_swappable requires
// indirectly_readable, which Unreal iterators do not model.
template <class I1, class I2 = I1>
concept indirectly_swappable =
    std::indirectly_swappable<I1, I2> || requires(const I1& a, const I2& b) { std::ranges::swap(*a, *b); };

// [alg.req.ind.cmp]
template <class I1, class I2, class R, class P1 = std::identity, class P2 = std::identity>
concept indirectly_comparable = indirect_binary_predicate<R, projected<I1, P1>, projected<I2, P2>>;

namespace detail {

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
    requires indirectly_swappable<I1, I2>
constexpr void relaxed_iter_swap(const I1& lhs, const I2& rhs) noexcept(nothrow_swappable_iters<I1, I2>()) {
    if constexpr (std::indirectly_swappable<I1, I2>) {
        std::ranges::iter_swap(lhs, rhs);
    } else {
        std::ranges::swap(*lhs, *rhs);
    }
}

} // namespace detail

ZR_END_NAMESPACE
