// ranges::all_of / any_of / none_of / find / find_if / count_if / search / contains /
// contains_subrange over std and Unreal containers, both build configurations.
#include "CoreMinimal.h"
#include "Containers/ChunkedArray.h"

#include "zr/algorithm.h"
#include "zr/ranges/views/all.h"
#include "zr/ranges/views/as_input_view.h"
#include "zr/ranges/views/concat_view.h"
#include "zr/ranges/views/filter_view.h"
#include "zr/ranges/views/iota_view.h"
#include "zr/unreal/ue_range_traits.h"

#include <array>
#include <cstddef>
#include <forward_list>
#include <functional>
#include <iterator>
#include <ranges>
#include <string>
#include <type_traits>
#include <vector>

#include <gtest/gtest.h>

using namespace zr::ranges;

namespace {
struct FDevice {
    int Id = 0;
    bool bActive = false;
};

constexpr bool is_even(int x) { return x % 2 == 0; }

template <class R> std::vector<int> collect(R&& r) {
    std::vector<int> out;
    for (auto&& x : r) {
        out.push_back(static_cast<int>(x));
    }
    return out;
}

// [alg.search]: subrange<I1>, and borrowed_subrange_t<R1> whatever R2 is.
static_assert(std::is_same_v<decltype(search(std::declval<TSet<int>&>(), TArray<int>{})), subrange<iterator_t<TSet<int>&>>>);
static_assert(std::is_same_v<decltype(search(TArray<int>{}, std::declval<TArray<int>&>())), std::ranges::dangling>);

// [alg.search]: forward ranges and forward iterators, indirectly comparable.
template <class R1, class R2>
concept searchable = requires(R1& r1, R2& r2) { search(r1, r2); };
template <class I1, class I2>
concept searchable_iterators = requires(I1 i1, I2 i2) { search(i1, i1, i2, i2); };
using single_pass = as_input_view<views::all_t<TArray<int>&>>;
static_assert(searchable<TSet<int>, std::forward_list<int>> && !searchable<single_pass, TArray<int>> && !searchable<TArray<int>, single_pass>);
static_assert(searchable_iterators<iterator_t<TSet<int>>, const int*> && !searchable_iterators<std::istream_iterator<int>, const int*>);
static_assert(!searchable<TArray<int>, std::vector<std::string>> && !searchable_iterators<int*, std::string*>);

// [alg.contains]: bool, on a temporary too; input ranges and iterators, the projected value
// equality comparable with T.
static_assert(std::is_same_v<decltype(contains(TArray<int>{}, 1)), bool>);
template <class R, class T, class... Proj>
concept containable = requires(R& r, const T& value, Proj... proj) { contains(r, value, proj...); };
template <class I, class T>
concept containable_iterators = requires(I i, const T& value) { contains(i, i, value); };
static_assert(containable<single_pass, int> && containable<TSet<int>, long> && containable<TArray<FDevice>, int, int FDevice::*>);
static_assert(containable_iterators<std::istream_iterator<int>, int> && containable_iterators<iterator_t<TChunkedArray<int>>, int>);
static_assert(!containable<TArray<int>, std::string> && !containable<TArray<FDevice>, int> && !containable_iterators<int*, std::string>);

// [alg.contains]: bool, on temporaries too; constrained as search.
static_assert(std::is_same_v<decltype(contains_subrange(TArray<int>{}, TSet<int>{})), bool>);
template <class R1, class R2>
concept subrange_containable = requires(R1& r1, R2& r2) { contains_subrange(r1, r2); };
template <class I1, class I2>
concept subrange_containable_iterators = requires(I1 i1, I2 i2) { contains_subrange(i1, i1, i2, i2); };
static_assert(subrange_containable<TSet<int>, std::forward_list<int>> && subrange_containable_iterators<iterator_t<TSet<int>>, const int*>);
static_assert(!subrange_containable<single_pass, TArray<int>> && !subrange_containable<TArray<int>, single_pass>);
static_assert(!subrange_containable_iterators<std::istream_iterator<int>, const int*> && !subrange_containable_iterators<int*, std::string*>);
static_assert(!subrange_containable<TArray<int>, std::vector<std::string>>);

} // namespace

// [alg.any.of]
TEST(Algorithm, AnyOf) {
    TArray<int> array{1, 3, 5};
    TSet<int> set{7, 8};
    EXPECT_FALSE(any_of(array, is_even));
    EXPECT_TRUE(any_of(set, is_even));
    EXPECT_TRUE(any_of(views::concat(array, set), is_even)); // several ranges: one concat
    EXPECT_TRUE(any_of(array.begin(), array.end(), [](int x) { return x == 3; }));
    EXPECT_FALSE(any_of(TArray<int>{}, is_even));
    TArray<FDevice> devices{{1, false}, {2, true}};
    EXPECT_TRUE(any_of(devices, std::identity{}, &FDevice::bActive)); // projection is the predicate input
    EXPECT_TRUE(any_of(devices, is_even, &FDevice::Id));
    TMap<int, int> map{{1, 10}, {2, 21}};
    EXPECT_TRUE(any_of(map, [](int v) { return v % 2 != 0; }, [](const TPair<int, int>& p) { return p.Value; }));
}

// [alg.all.of], [alg.none.of]
TEST(Algorithm, AllOfNoneOf) {
    TArray<int> evens{2, 4};
    TSet<int> odds{1, 3};
    EXPECT_TRUE(all_of(evens, is_even));
    EXPECT_FALSE(all_of(views::concat(evens, odds), is_even));
    EXPECT_TRUE(all_of(TArray<int>{}, is_even)); // vacuous
    EXPECT_TRUE(none_of(odds, is_even));
    EXPECT_FALSE(none_of(evens.begin(), evens.end(), is_even));
    TArray<FDevice> devices{{1, true}, {2, true}};
    EXPECT_TRUE(all_of(devices, std::identity{}, &FDevice::bActive));
    EXPECT_TRUE(none_of(devices, [](int id) { return id > 2; }, &FDevice::Id));
}

// [alg.find]
TEST(Algorithm, Find) {
    TArray<int> array{1, 4, 6};
    EXPECT_EQ(*find(array, 4), 4);
    EXPECT_FALSE(find(array, 5) != array.end());
    TSet<FString> names{TEXT("a"), TEXT("b")};
    EXPECT_TRUE(find(names, FString(TEXT("b"))) != names.end());
    TArray<FDevice> devices{{1, false}, {2, true}};
    EXPECT_TRUE((*find(devices, 2, &FDevice::Id)).bActive);
    TArray<TPair<int, int>> pairs{{1, 10}, {2, 20}};
    EXPECT_EQ((*find(pairs, {2, 20}, [](const TPair<int, int>& p) { return std::pair(p.Key, p.Value); })).Key, 2); // T defaults to the projected value
    static_assert(std::is_same_v<decltype(find(TArray<int>{}, 1)), std::ranges::dangling>);
}

TEST(Algorithm, FindIf) {
    TArray<int> array{1, 4, 6};
    auto it = find_if(array, is_even);
    ASSERT_TRUE(it != array.end());
    EXPECT_EQ(*it, 4);
    *it = 5;
    EXPECT_EQ(array[1], 5);
    EXPECT_FALSE(find_if(array, [](int x) { return x > 9; }) != array.end());

    TSet<int> set{1, 3, 8};
    EXPECT_EQ(*find_if(set, is_even), 8);
    TArray<FDevice> devices{{1, false}, {2, true}};
    EXPECT_EQ((*find_if(devices, std::identity{}, &FDevice::bActive)).Id, 2);

    auto even = array | views::filter(is_even);
    EXPECT_EQ(*find_if(even, [](int x) { return x == 6; }), 6);
}

TEST(Algorithm, FindIfDanglingOnTemporaries) {
    // A temporary owning range yields std::ranges::dangling, not an iterator into it.
    static_assert(std::is_same_v<decltype(find_if(TArray<int>{}, is_even)), std::ranges::dangling>);
    static_assert(std::is_same_v<decltype(find_if(std::vector<int>{}, is_even)), std::ranges::dangling>);
    TArray<int> array{1, 2};
    static_assert(std::is_same_v<decltype(find_if(views::all(array), is_even)), iterator_t<ref_view<TArray<int>>>>);
    EXPECT_EQ(*find_if(views::all(array), is_even), 2);
}

// [alg.count]
TEST(Algorithm, CountIf) {
    TArray<int> array{1, 2, 3, 4};
    TSet<int> set{6};
    EXPECT_EQ(count_if(array, is_even), 2);
    EXPECT_EQ(count_if(views::concat(array, set), is_even), 3);
    EXPECT_EQ(count_if(array.begin(), array.end(), [](int x) { return x > 2; }), 2);
    static_assert(std::is_same_v<decltype(count_if(array, is_even)), std::ptrdiff_t>);
    TArray<FDevice> devices{{1, true}, {2, false}, {3, true}};
    EXPECT_EQ(count_if(devices, std::identity{}, &FDevice::bActive), 2);
}

// [alg.search]
TEST(Algorithm, Search) {
    TArray<int> array{1, 2, 3, 2, 3, 4};
    std::vector<int> needle{2, 3, 4};
    auto found = search(array, needle);
    EXPECT_EQ(distance(array.begin(), found.begin()), 3); // not the partial match at 1
    EXPECT_EQ(collect(found), needle);

    // Iterators that are never assignable (TSet), with a void `++` and an asymmetric `!=`
    // (TChunkedArray), on either side.
    TSet<int> set{5, 6, 7, 8};
    TChunkedArray<int> chunked{6, 7};
    EXPECT_EQ(collect(search(set, chunked)), (std::vector{6, 7}));
    EXPECT_EQ(collect(search(chunked, TSet<int>{7})), (std::vector{7}));

    auto pair = search(set.begin(), set.end(), chunked.begin(), chunked.end());
    EXPECT_EQ(distance(set.begin(), pair.begin()), 1);
    // A sentinel of another type: the unbounded iota_view's.
    EXPECT_EQ(*search(views::iota(0), std::array{3, 4}).begin(), 3);
}

TEST(Algorithm, SearchWithoutMatch) {
    TArray<int> array{1, 2, 3};
    TArray<int> none;
    TChunkedArray<int> chunked{1, 2, 3};
    for (const auto& needle : {std::vector{3, 4}, std::vector{2, 1}, std::vector{1, 2, 3, 4}}) { // {last1, last1}
        auto found = search(array, needle);
        EXPECT_TRUE(found.empty());
        EXPECT_FALSE(found.begin() != array.end());
        EXPECT_TRUE(search(chunked, needle).empty());
    }
    EXPECT_TRUE(search(none, array).empty());
}

TEST(Algorithm, SearchEmptyNeedle) {
    TArray<int> array{1, 2, 3};
    auto found = search(array, TSet<int>{}); // {first1, first1}
    EXPECT_TRUE(found.empty());
    EXPECT_FALSE(found.begin() != array.begin());
}

TEST(Algorithm, SearchPredicateAndProjections) {
    TArray<FDevice> devices{{1, false}, {2, true}, {3, true}, {4, false}};
    auto active = search(devices, std::array{true, true}, {}, &FDevice::bActive);
    EXPECT_EQ((*active.begin()).Id, 2);
    EXPECT_EQ(distance(active), 2);
    TMap<int, int> map{{1, 30}, {2, 40}};
    auto tens = search(devices, map, {}, &FDevice::Id, [](const TPair<int, int>& p) { return p.Value / 10; });
    EXPECT_EQ((*tens.begin()).Id, 3);
    EXPECT_EQ(distance(tens), 2);

    // pred(proj1(*i), proj2(*j)), in that order.
    TArray<int> array{5, 1, 2, 9};
    auto below = search(array, std::array{2, 3}, std::ranges::less{});
    EXPECT_EQ(distance(array.begin(), below.begin()), 1);
}

// [alg.contains]
TEST(Algorithm, Contains) {
    TArray<int> array{1, 4, 6};
    EXPECT_TRUE(contains(array, 4));
    EXPECT_FALSE(contains(array, 5));
    EXPECT_FALSE(contains(TArray<int>{}, 1));
    EXPECT_TRUE(contains(array.begin(), array.end(), 6));
    EXPECT_FALSE(contains(array.begin(), array.begin(), 1));
    TSet<FString> names{TEXT("a"), TEXT("b")};
    EXPECT_TRUE(contains(names, FString(TEXT("b"))));
    EXPECT_FALSE(contains(names, FString(TEXT("c"))));

    // An asymmetric `!=` (TChunkedArray), a sentinel of another type (the unbounded
    // iota_view's) and a single-pass range.
    TChunkedArray<int> chunked{6, 7};
    EXPECT_TRUE(contains(chunked, 7));
    EXPECT_FALSE(contains(chunked, 8));
    EXPECT_TRUE(contains(chunked.begin(), chunked.end(), 6));
    EXPECT_TRUE(contains(views::iota(0), 3));
    EXPECT_TRUE(contains(views::as_input(array), 6));
    EXPECT_FALSE(contains(views::as_input(array), 2));
}

TEST(Algorithm, ContainsProjection) {
    TArray<FDevice> devices{{1, false}, {2, false}};
    EXPECT_TRUE(contains(devices, 2, &FDevice::Id));
    EXPECT_FALSE(contains(devices, 3, &FDevice::Id));
    EXPECT_FALSE(contains(devices, true, &FDevice::bActive));
    TMap<int, int> map{{1, 30}, {2, 40}};
    EXPECT_TRUE(contains(map, 40, [](const TPair<int, int>& p) { return p.Value; }));
    TArray<TPair<int, int>> pairs{{1, 10}, {2, 20}};
    auto as_pair = [](const TPair<int, int>& p) { return std::pair(p.Key, p.Value); };
    EXPECT_TRUE(contains(pairs, {2, 20}, as_pair)); // T defaults to the projected value
    EXPECT_FALSE(contains(pairs, {2, 10}, as_pair));
}

TEST(Algorithm, ContainsSubrange) {
    TArray<int> array{1, 2, 3, 2, 3, 4};
    EXPECT_TRUE(contains_subrange(array, std::vector{2, 3, 4}));
    EXPECT_TRUE(contains_subrange(array, array));
    for (const auto& needle : {std::vector{3, 3}, std::vector{4, 5}, std::vector{1, 2, 3, 2, 3, 4, 5}}) {
        EXPECT_FALSE(contains_subrange(array, needle));
    }

    // Iterators that are never assignable (TSet), with a void `++` and an asymmetric `!=`
    // (TChunkedArray), on either side; a sentinel of another type (the unbounded iota_view's).
    TSet<int> set{5, 6, 7, 8};
    TChunkedArray<int> chunked{6, 7};
    EXPECT_TRUE(contains_subrange(set, chunked));
    EXPECT_FALSE(contains_subrange(chunked, set));
    EXPECT_TRUE(contains_subrange(chunked, TSet<int>{7}));
    EXPECT_TRUE(contains_subrange(set.begin(), set.end(), chunked.begin(), chunked.end()));
    EXPECT_FALSE(contains_subrange(chunked.begin(), chunked.end(), set.begin(), set.end()));
    EXPECT_TRUE(contains_subrange(views::iota(0), std::array{3, 4}));
}

TEST(Algorithm, ContainsSubrangeEmptyNeedle) {
    TArray<int> array{1, 2, 3};
    TArray<int> none;
    EXPECT_TRUE(contains_subrange(array, none)); // first2 == last2
    EXPECT_TRUE(contains_subrange(none, TSet<int>{}));
    EXPECT_TRUE(contains_subrange(TChunkedArray<int>{}, none));
    EXPECT_TRUE(contains_subrange(array.begin(), array.end(), none.begin(), none.end()));
    EXPECT_FALSE(contains_subrange(none, array));
}

TEST(Algorithm, ContainsSubrangePredicateAndProjections) {
    TArray<FDevice> devices{{1, false}, {2, true}, {3, true}, {4, false}};
    EXPECT_TRUE(contains_subrange(devices, std::array{true, true}, {}, &FDevice::bActive));
    EXPECT_FALSE(contains_subrange(devices, std::array{true, true, true}, {}, &FDevice::bActive));
    TMap<int, int> map{{1, 30}, {2, 40}};
    auto tens = [](const TPair<int, int>& p) { return p.Value / 10; };
    EXPECT_TRUE(contains_subrange(devices, map, {}, &FDevice::Id, tens));
    EXPECT_FALSE(contains_subrange(devices, map, std::ranges::greater{}, &FDevice::Id, tens));

    // pred(proj1(*i), proj2(*j)), in that order.
    TArray<int> array{5, 1, 2, 9};
    EXPECT_TRUE(contains_subrange(array, std::array{2, 3}, std::ranges::less{}));
    EXPECT_FALSE(contains_subrange(array, std::array{1, 1}, std::ranges::less{}));
}
