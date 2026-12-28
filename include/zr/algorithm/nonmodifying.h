// Copyright (c) 2025-2026 Zuru Tech Italy S.r.l.
// SPDX-License-Identifier: Apache-2.0
#pragma once

#include "zr/config.h"
#include "zr/iterator/concepts.h"
#include "zr/iterator/indirect_requirements.h"
#include "zr/ranges/dangling.h"
#include "zr/ranges/range_access.h"
#include "zr/ranges/range_concepts.h"
#include "zr/ranges/views/subrange.h"

#include <functional>
#include <utility>

/**
 * @file nonmodifying.h
 *
 * @brief [alg.nonmodifying] all_of, any_of, none_of, find, find_if, find_if_not, count,
 *        count_if, search, contains, contains_subrange.
 *
 * Algorithm function objects ([alg.func.obj]) with the iterator/sentinel and range overloads.
 * For several ranges, concatenate: `any_of(views::concat(a, b), pred)`.
 */

ZR_BEGIN_NAMESPACE_RANGES

// DEVIATION (all algorithms): I and S model the relaxed input_iterator, forward_iterator and
// sentinel_for (iterator/concepts.h); `first == last` is detail::iter_equal: Unreal iterators are
// not std::input_iterator and may have only `!=`.

// [alg.all.of]
struct all_of_fn {
    template <input_iterator I, sentinel_for<I> S, class Proj = std::identity, indirect_unary_predicate<projected<I, Proj>> Pred>
    constexpr bool operator()(I first, S last, Pred pred, Proj proj = {}) const {
        for (; !detail::iter_equal(first, last); ++first) {
            if (!std::invoke(pred, std::invoke(proj, *first))) {
                return false;
            }
        }
        return true;
    }

    template <input_range R, class Proj = std::identity, indirect_unary_predicate<projected<iterator_t<R>, Proj>> Pred>
    constexpr bool operator()(R&& r, Pred pred, Proj proj = {}) const { // NOLINT(cppcoreguidelines-missing-std-forward)
        return (*this)(zr::ranges::begin(r), zr::ranges::end(r), std::move(pred), std::move(proj));
    }
};

inline constexpr all_of_fn all_of{};

// [alg.any.of]
struct any_of_fn {
    template <input_iterator I, sentinel_for<I> S, class Proj = std::identity, indirect_unary_predicate<projected<I, Proj>> Pred>
    constexpr bool operator()(I first, S last, Pred pred, Proj proj = {}) const {
        for (; !detail::iter_equal(first, last); ++first) {
            if (std::invoke(pred, std::invoke(proj, *first))) {
                return true;
            }
        }
        return false;
    }

    template <input_range R, class Proj = std::identity, indirect_unary_predicate<projected<iterator_t<R>, Proj>> Pred>
    constexpr bool operator()(R&& r, Pred pred, Proj proj = {}) const { // NOLINT(cppcoreguidelines-missing-std-forward)
        return (*this)(zr::ranges::begin(r), zr::ranges::end(r), std::move(pred), std::move(proj));
    }
};

inline constexpr any_of_fn any_of{};

// [alg.none.of]
struct none_of_fn {
    template <input_iterator I, sentinel_for<I> S, class Proj = std::identity, indirect_unary_predicate<projected<I, Proj>> Pred>
    constexpr bool operator()(I first, S last, Pred pred, Proj proj = {}) const {
        return !any_of(std::move(first), std::move(last), std::move(pred), std::move(proj));
    }

    template <input_range R, class Proj = std::identity, indirect_unary_predicate<projected<iterator_t<R>, Proj>> Pred>
    constexpr bool operator()(R&& r, Pred pred, Proj proj = {}) const { // NOLINT(cppcoreguidelines-missing-std-forward)
        return !any_of(zr::ranges::begin(r), zr::ranges::end(r), std::move(pred), std::move(proj));
    }
};

inline constexpr none_of_fn none_of{};

// [alg.find]
struct find_fn {
    template <input_iterator I, sentinel_for<I> S, class Proj = std::identity, class T = projected_value_t<I, Proj>>
        requires indirect_binary_predicate<std::ranges::equal_to, projected<I, Proj>, const T*>
    constexpr I operator()(I first, S last, const T& value, Proj proj = {}) const {
        for (; !detail::iter_equal(first, last); ++first) {
            if (std::invoke(proj, *first) == value) {
                break;
            }
        }
        return first;
    }

    template <input_range R, class Proj = std::identity, class T = projected_value_t<iterator_t<R>, Proj>>
        requires indirect_binary_predicate<std::ranges::equal_to, projected<iterator_t<R>, Proj>, const T*>
    constexpr borrowed_iterator_t<R> operator()(R&& r, const T& value, Proj proj = {}) const { // NOLINT(cppcoreguidelines-missing-std-forward)
        return (*this)(zr::ranges::begin(r), zr::ranges::end(r), value, std::move(proj));
    }
};

inline constexpr find_fn find{};

struct find_if_fn {
    template <input_iterator I, sentinel_for<I> S, class Proj = std::identity, indirect_unary_predicate<projected<I, Proj>> Pred>
    constexpr I operator()(I first, S last, Pred pred, Proj proj = {}) const {
        for (; !detail::iter_equal(first, last); ++first) {
            if (std::invoke(pred, std::invoke(proj, *first))) {
                break;
            }
        }
        return first;
    }

    template <input_range R, class Proj = std::identity, indirect_unary_predicate<projected<iterator_t<R>, Proj>> Pred>
    constexpr borrowed_iterator_t<R> operator()(R&& r, Pred pred, Proj proj = {}) const { // NOLINT(cppcoreguidelines-missing-std-forward)
        return (*this)(zr::ranges::begin(r), zr::ranges::end(r), std::move(pred), std::move(proj));
    }
};

inline constexpr find_if_fn find_if{};

struct find_if_not_fn {
    template <input_iterator I, sentinel_for<I> S, class Proj = std::identity, indirect_unary_predicate<projected<I, Proj>> Pred>
    constexpr I operator()(I first, S last, Pred pred, Proj proj = {}) const {
        for (; !detail::iter_equal(first, last); ++first) {
            if (!std::invoke(pred, std::invoke(proj, *first))) {
                break;
            }
        }
        return first;
    }

    template <input_range R, class Proj = std::identity, indirect_unary_predicate<projected<iterator_t<R>, Proj>> Pred>
    constexpr borrowed_iterator_t<R> operator()(R&& r, Pred pred, Proj proj = {}) const { // NOLINT(cppcoreguidelines-missing-std-forward)
        return (*this)(zr::ranges::begin(r), zr::ranges::end(r), std::move(pred), std::move(proj));
    }
};

inline constexpr find_if_not_fn find_if_not{};

// [alg.count]
struct count_fn {
    template <input_iterator I, sentinel_for<I> S, class Proj = std::identity, class T = projected_value_t<I, Proj>>
        requires indirect_binary_predicate<std::ranges::equal_to, projected<I, Proj>, const T*>
    constexpr iter_difference_t<I> operator()(I first, S last, const T& value, Proj proj = {}) const {
        iter_difference_t<I> counter = 0;
        for (; !detail::iter_equal(first, last); ++first) {
            if (std::invoke(proj, *first) == value) {
                ++counter;
            }
        }
        return counter;
    }

    template <input_range R, class Proj = std::identity, class T = projected_value_t<iterator_t<R>, Proj>>
        requires indirect_binary_predicate<std::ranges::equal_to, projected<iterator_t<R>, Proj>, const T*>
    constexpr range_difference_t<R> operator()(R&& r, const T& value, Proj proj = {}) const { // NOLINT(cppcoreguidelines-missing-std-forward)
        return (*this)(zr::ranges::begin(r), zr::ranges::end(r), value, std::move(proj));
    }
};

inline constexpr count_fn count{};

struct count_if_fn {
    template <input_iterator I, sentinel_for<I> S, class Proj = std::identity, indirect_unary_predicate<projected<I, Proj>> Pred>
    constexpr iter_difference_t<I> operator()(I first, S last, Pred pred, Proj proj = {}) const {
        iter_difference_t<I> counter = 0;
        for (; !detail::iter_equal(first, last); ++first) {
            if (std::invoke(pred, std::invoke(proj, *first))) {
                ++counter;
            }
        }
        return counter;
    }

    template <input_range R, class Proj = std::identity, indirect_unary_predicate<projected<iterator_t<R>, Proj>> Pred>
    constexpr range_difference_t<R> operator()(R&& r, Pred pred, Proj proj = {}) const { // NOLINT(cppcoreguidelines-missing-std-forward)
        return (*this)(zr::ranges::begin(r), zr::ranges::end(r), std::move(pred), std::move(proj));
    }
};

inline constexpr count_if_fn count_if{};

// [alg.search]
struct search_fn {
    template <forward_iterator I1, sentinel_for<I1> S1, forward_iterator I2, sentinel_for<I2> S2, class Pred = std::ranges::equal_to,
              class Proj1 = std::identity, class Proj2 = std::identity>
        requires indirectly_comparable<I1, I2, Pred, Proj1, Proj2>
    constexpr subrange<I1> operator()(I1 first1, S1 last1, I2 first2, S2 last2, Pred pred = {}, Proj1 proj1 = {}, Proj2 proj2 = {}) const {
        for (;; ++first1) {
            // Copies, never assignments: Unreal iterators are not assignable.
            I1 it1 = first1;
            I2 it2 = first2;
            for (;;) {
                if (detail::iter_equal(it2, last2)) {
                    return {std::move(first1), std::move(it1)};
                }
                if (detail::iter_equal(it1, last1)) {
                    return {it1, it1};
                }
                if (!std::invoke(pred, std::invoke(proj1, *it1), std::invoke(proj2, *it2))) {
                    break;
                }
                ++it1;
                ++it2;
            }
        }
    }

    template <forward_range R1, forward_range R2, class Pred = std::ranges::equal_to, class Proj1 = std::identity, class Proj2 = std::identity>
        requires indirectly_comparable<iterator_t<R1>, iterator_t<R2>, Pred, Proj1, Proj2>
    constexpr borrowed_subrange_t<R1> operator()(R1&& r1, R2&& r2, Pred pred = {}, Proj1 proj1 = {}, Proj2 proj2 = {}) const { // NOLINT(cppcoreguidelines-missing-std-forward)
        return (*this)(zr::ranges::begin(r1), zr::ranges::end(r1), zr::ranges::begin(r2), zr::ranges::end(r2), std::move(pred), std::move(proj1),
                       std::move(proj2));
    }
};

inline constexpr search_fn search{};

// [alg.contains]
struct contains_fn {
    template <input_iterator I, sentinel_for<I> S, class Proj = std::identity, class T = projected_value_t<I, Proj>>
        requires indirect_binary_predicate<std::ranges::equal_to, projected<I, Proj>, const T*>
    constexpr bool operator()(I first, S last, const T& value, Proj proj = {}) const {
        return !detail::iter_equal(find(std::move(first), last, value, std::move(proj)), last);
    }

    template <input_range R, class Proj = std::identity, class T = projected_value_t<iterator_t<R>, Proj>>
        requires indirect_binary_predicate<std::ranges::equal_to, projected<iterator_t<R>, Proj>, const T*>
    constexpr bool operator()(R&& r, const T& value, Proj proj = {}) const { // NOLINT(cppcoreguidelines-missing-std-forward)
        return (*this)(zr::ranges::begin(r), zr::ranges::end(r), value, std::move(proj));
    }
};

inline constexpr contains_fn contains{};

struct contains_subrange_fn {
    template <forward_iterator I1, sentinel_for<I1> S1, forward_iterator I2, sentinel_for<I2> S2, class Pred = std::ranges::equal_to,
              class Proj1 = std::identity, class Proj2 = std::identity>
        requires indirectly_comparable<I1, I2, Pred, Proj1, Proj2>
    constexpr bool operator()(I1 first1, S1 last1, I2 first2, S2 last2, Pred pred = {}, Proj1 proj1 = {}, Proj2 proj2 = {}) const {
        return detail::iter_equal(first2, last2) ||
               !search(std::move(first1), std::move(last1), std::move(first2), std::move(last2), std::move(pred), std::move(proj1), std::move(proj2))
                    .empty();
    }

    template <forward_range R1, forward_range R2, class Pred = std::ranges::equal_to, class Proj1 = std::identity, class Proj2 = std::identity>
        requires indirectly_comparable<iterator_t<R1>, iterator_t<R2>, Pred, Proj1, Proj2>
    constexpr bool operator()(R1&& r1, R2&& r2, Pred pred = {}, Proj1 proj1 = {}, Proj2 proj2 = {}) const { // NOLINT(cppcoreguidelines-missing-std-forward)
        return (*this)(zr::ranges::begin(r1), zr::ranges::end(r1), zr::ranges::begin(r2), zr::ranges::end(r2), std::move(pred), std::move(proj1),
                       std::move(proj2));
    }
};

inline constexpr contains_subrange_fn contains_subrange{};

ZR_END_NAMESPACE_RANGES
