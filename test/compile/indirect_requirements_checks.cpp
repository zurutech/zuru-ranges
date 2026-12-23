// Compile-only checks: projected ([projected]), indirect-value-t ([indirectcallable.traits]),
// the indirect callable concepts ([indirectcallable.indirectinvocable]), indirectly_comparable and
// indirectly_swappable ([alg.req]) over std and Unreal iterators. Built as an OBJECT library,
// never run.
#include "CoreMinimal.h"

#include "zr/iterator/indirect_requirements.h"
#include "zr/ranges/range_concepts.h"
#include "zr/unreal/ue_range_traits.h"

#include <cstddef>
#include <functional>
#include <iterator>
#include <string>
#include <type_traits>

namespace {
using zr::ranges::iterator_t;

// An Unreal class iterator: std::projected and the std indirect concepts reject it.
using set_it = iterator_t<TSet<int>>;
using map_it = iterator_t<TMap<int, int>>;
static_assert(!std::indirectly_readable<set_it> && !std::weakly_incrementable<set_it>);

// A projection that returns a prvalue.
struct to_long {
    long operator()(const int&) const;
};
using key = int TPair<int, int>::*;

template <class I, class Proj>
concept can_project = requires { typename zr::projected<I, Proj>; };

template <class I, class Proj>
concept has_projected_value = requires { typename zr::projected_value_t<I, Proj>; };

template <class T>
concept has_difference_type = requires { typename T::difference_type; };

// [projected]: value_type and operator*; difference_type only if I models weakly_incrementable.
using long_of_int = zr::projected<int*, to_long>;
using long_of_set = zr::projected<set_it, to_long>;
static_assert(std::is_same_v<long_of_int::value_type, long> && std::is_same_v<zr::iter_reference_t<long_of_int>, long>);
static_assert(std::is_same_v<long_of_set::value_type, long> && std::is_same_v<zr::iter_reference_t<zr::projected<map_it, key>>, int&>);
static_assert(std::is_same_v<long_of_int::difference_type, std::ptrdiff_t> && !has_difference_type<long_of_set>);
static_assert(can_project<set_it, to_long> && !can_project<int, to_long> && !can_project<std::string*, to_long>);

// P2538R1: I is not an associated entity of projected<I, Proj>, so `*it` does not complete
// holder<incomplete>.
struct incomplete;
template <class T> struct holder {
    T value;
};
static_assert(zr::indirect_unary_predicate<bool (*)(holder<incomplete>*), zr::projected<holder<incomplete>**, std::identity>>);

// [indirectcallable.traits] (P2609R3): the projection of the value, not a reference to the
// value type of the projected.
static_assert(std::is_same_v<zr::detail::indirect_value_t<int*>, int&> && std::is_same_v<zr::detail::indirect_value_t<set_it>, int&>);
static_assert(std::is_same_v<zr::detail::indirect_value_t<long_of_int>, long> && std::is_same_v<zr::detail::indirect_value_t<long_of_set>, long>);
static_assert(std::is_same_v<zr::detail::indirect_value_t<zr::projected<long_of_set, std::identity>>, long&&>);
static_assert(zr::indirect_unary_predicate<bool (*)(long&&), long_of_set>);

// A class derived from a projected is not one.
struct derived : long_of_int {};
static_assert(std::is_same_v<zr::detail::indirect_value_t<derived>, long&>);

// [iterator.synopsis] projected_value_t (P2248R8).
static_assert(std::is_same_v<zr::projected_value_t<set_it, to_long>, long> && std::is_same_v<zr::projected_value_t<map_it, key>, int>);
static_assert(!has_projected_value<std::string*, to_long> && !has_projected_value<int, to_long>);

// [indirectcallable.indirectinvocable] over the projected of an Unreal iterator: what a consumer
// constrains a projection-taking algorithm with.
static_assert(zr::indirectly_regular_unary_invocable<to_long, set_it> && !zr::indirectly_regular_unary_invocable<to_long, std::string*>);
static_assert(zr::indirect_unary_predicate<bool (*)(long), long_of_set> && !zr::indirect_unary_predicate<bool (*)(std::string), long_of_set>);
// [alg.find], [alg.count]: against the value, as a `const T*`.
static_assert(zr::indirect_binary_predicate<std::ranges::equal_to, long_of_set, const long*>);
static_assert(!zr::indirect_binary_predicate<std::ranges::equal_to, long_of_set, const std::string*>);

// [alg.req.ind.cmp]
static_assert(zr::indirectly_comparable<set_it, const int*, std::ranges::equal_to>);
static_assert(zr::indirectly_comparable<map_it, set_it, std::ranges::less, key, to_long>);
static_assert(!zr::indirectly_comparable<set_it, std::string*, std::ranges::equal_to> && !zr::indirectly_comparable<set_it, int*, std::ranges::less, key>);

// [alg.req.ind.swap]: also through ranges::swap(*a, *b).
static_assert(zr::indirectly_swappable<set_it> && zr::indirectly_swappable<int*, set_it> && !std::indirectly_swappable<set_it>);
static_assert(!zr::indirectly_swappable<iterator_t<const TSet<int>>> && !zr::indirectly_swappable<set_it, std::string*>);
} // namespace
