// Compile-only checks: the empty helper types of the adaptors (the iterator_category holder,
// the cache that is not needed) add nothing to an iterator or to a view, and a cached begin()
// adds one distance where the base allows. Sizes are compared with one another, not with a
// number: they change with the standard library and its debug modes. Built as an OBJECT
// library, never run.
#include "zr/ranges.h"

#include <cstddef>
#include <deque>
#include <iterator>
#include <list>
#include <optional>
#include <tuple>
#include <utility>
#include <vector>

namespace {
using namespace zr::ranges;

struct Fn {
    int operator()(int x) const { return x; }
};
struct ToRef {
    int& operator()(int& x) const { return x; }
};
struct ToPair {
    std::pair<int, int> operator()(int x) const { return {x, x}; }
};
struct Pred {
    bool operator()(const auto&) const { return true; }
};

using Ints = ref_view<std::vector<int>>;
using Rows = ref_view<std::vector<std::vector<int>>>;
using Cubes = ref_view<std::vector<std::vector<std::vector<int>>>>;
using Input = as_input_view<Ints>;

// Iterators. An adaptor level adds a pointer to its view and nothing else, whether the two
// levels have the same iterator_category, different ones or none.
template <class Outer, class Inner>
inline constexpr bool one_pointer_more = sizeof(iterator_t<Outer>) == sizeof(iterator_t<Inner>) + sizeof(void*);

using Mapped = transform_view<Ints, Fn>;
using Kept = filter_view<Ints, Pred>;
using Chained = concat_view<Ints, Ints>;

static_assert(one_pointer_more<transform_view<Mapped, Fn>, Mapped>);
static_assert(one_pointer_more<filter_view<Mapped, Pred>, Mapped>);
static_assert(one_pointer_more<transform_view<Kept, Fn>, Kept>);
static_assert(one_pointer_more<filter_view<Kept, Pred>, Kept>);
static_assert(one_pointer_more<transform_view<Chained, ToRef>, Chained>);
static_assert(one_pointer_more<transform_view<transform_view<Input, Fn>, Fn>, transform_view<Input, Fn>>);
static_assert(one_pointer_more<filter_view<filter_view<Input, Pred>, Pred>, filter_view<Input, Pred>>);
static_assert(sizeof(iterator_t<transform_view<transform_view<transform_view<Mapped, Fn>, Fn>, Fn>>)
              == sizeof(iterator_t<Ints>) + 4 * sizeof(void*));

// The iterators that are not "base iterator plus pointer": elements (the base iterator alone),
// zip (a tuple of them), join (outer, optional inner, pointer).
static_assert(sizeof(iterator_t<elements_view<transform_view<Ints, ToPair>, 0>>) == sizeof(iterator_t<transform_view<Ints, ToPair>>));
static_assert(sizeof(iterator_t<zip_view<Mapped, Mapped>>) == sizeof(std::tuple<iterator_t<Mapped>, iterator_t<Mapped>>));
static_assert(sizeof(iterator_t<join_view<filter_view<Rows, Pred>>>)
              == sizeof(iterator_t<filter_view<Rows, Pred>>) + sizeof(std::optional<iterator_t<std::vector<int>>>) + sizeof(void*));

// Views. An empty marked member is not free everywhere: ZR_NO_UNIQUE_ADDRESS expands to
// nothing under clang-cl before 18 (zr/config.h), and MSVC 14.32 to 14.41 give such a member
// room of its own in a class that has an empty base, as every view has. A class of that shape
// tells; the rows below hold where it is free.
template <class D> struct EmptyBase {};
struct Empty {};
struct ViewShaped : EmptyBase<ViewShaped> {
    void* p;
    ZR_NO_UNIQUE_ADDRESS Empty e;
};
inline constexpr bool marked_is_free = sizeof(ViewShaped) == sizeof(void*);
#if !defined(_MSC_VER)
static_assert(marked_is_free);
#endif

// A cache that is not needed takes no room: alone, twice in one view (join_view), in nested views.
template <class View, class Base, std::size_t Extra = 0>
inline constexpr bool adds_only = !marked_is_free || sizeof(View) == sizeof(Base) + Extra;

static_assert(adds_only<join_view<Rows>, Rows>);
static_assert(adds_only<join_view<join_view<Cubes>>, Cubes>);
static_assert(adds_only<drop_view<Ints>, Ints, sizeof(std::ptrdiff_t)>);
static_assert(adds_only<drop_view<drop_view<Ints>>, Ints, 2 * sizeof(std::ptrdiff_t)>);
static_assert(adds_only<drop_view<drop_view<drop_view<Ints>>>, Ints, 3 * sizeof(std::ptrdiff_t)>);
static_assert(adds_only<reverse_view<drop_view<Ints>>, drop_view<Ints>>);

// A function pointer as the predicate: the box of an empty one is not zero-size under clang-cl.
using Test = bool (*)(int);
static_assert(adds_only<filter_view<filter_view<Input, Test>, Test>, Input, 2 * sizeof(Test)>);

// A cached begin() is one distance over a base whose iterator has arithmetic, whatever the
// size of that iterator; over any other base it is the iterator and a flag.
using Same = bool (*)(int, int);
using Deque = ref_view<std::deque<int>>;
using List = ref_view<std::list<int>>;
using Open = subrange<int*, std::unreachable_sentinel_t>; // random access, not common, no size

static_assert(adds_only<filter_view<Ints, Test>, Ints, sizeof(Test) + sizeof(std::ptrdiff_t)>);
static_assert(adds_only<filter_view<Mapped, Test>, Mapped, sizeof(Test) + sizeof(std::ptrdiff_t)>);
static_assert(adds_only<filter_view<Deque, Test>, Deque, sizeof(Test) + sizeof(std::ptrdiff_t)>);
static_assert(adds_only<chunk_by_view<Ints, Same>, Ints, sizeof(Same) + sizeof(std::ptrdiff_t)>);
static_assert(adds_only<drop_view<Open>, Open, 2 * sizeof(std::ptrdiff_t)>);
static_assert(adds_only<reverse_view<Open>, Open, sizeof(std::ptrdiff_t)>);
static_assert(adds_only<filter_view<List, Test>, List, sizeof(Test) + sizeof(detail::non_propagating_cache<iterator_t<List>>)>);

// An unbounded iota_view stores its start and no bound. The bound is its first member: unlike
// a last one, an empty marked member there is free under every MSVC toolset.
struct BoundFirst : EmptyBase<BoundFirst> {
    ZR_NO_UNIQUE_ADDRESS Empty e;
    void* p;
};
inline constexpr bool first_is_free = sizeof(BoundFirst) == sizeof(void*);
#if !defined(_MSC_VER) || !defined(__clang__)
static_assert(first_is_free);
#endif

template <class W>
inline constexpr bool start_alone = !first_is_free || sizeof(iota_view<W>) == sizeof(W);

static_assert(start_alone<int>);
static_assert(start_alone<long long>);
static_assert(!first_is_free || sizeof(zip_view<iota_view<long long>, Ints>) == sizeof(std::tuple<long long, Ints>));
static_assert(sizeof(iota_view<int, int>) == 2 * sizeof(int));
} // namespace
