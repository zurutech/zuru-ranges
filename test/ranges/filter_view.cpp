// filter_view (stateless) over contiguous / forward / std bases, both build configurations.
#include "CoreMinimal.h"

#include "zr/ranges/range_concepts.h"
#include "zr/ranges/views/as_input_view.h"
#include "zr/ranges/views/chunk_by_view.h"
#include "zr/ranges/views/filter_view.h"
#include "zr/ranges/views/transform_view.h"
#include "zr/unreal/ue_range_traits.h"

#include <vector>

#include <gtest/gtest.h>

using namespace zr::ranges;

namespace {
constexpr bool is_even(int x) { return x % 2 == 0; }
constexpr bool over_three(int x) { return x > 3; }
constexpr int doubler(int x) { return x * 2; }

using arr_fv = decltype(views::filter(std::declval<TArray<int>&>(), is_even));
// filter caps at forward; never sized / random-access / contiguous.
static_assert(forward_range<arr_fv> && !random_access_range<arr_fv> && !sized_range<arr_fv> && !contiguous_range<arr_fv>);

// begin() const: over an input-only base that is const-iterable, and no other.
using input_fv = decltype(std::declval<TArray<int>&>() | views::as_input | views::filter(is_even));
static_assert(input_range<const input_fv>);
static_assert(!range<const arr_fv>);

// A base without a const begin(). Clang < 16 substitutes the requires-clause of begin() const
// when filter_view is instantiated: naming iterator_t<const V> in it is an error there.
using nested_fv = decltype(std::declval<TArray<int>&>() | views::filter(is_even) | views::filter(over_three));
static_assert(forward_range<nested_fv> && !range<const nested_fv>);
} // namespace

TEST(FilterView, FiltersUnrealContainer) {
    TArray<int> a{1, 2, 3, 4, 5, 6};
    int sum = 0;
    for (int x : views::filter(a, is_even)) {
        sum += x;
    }
    EXPECT_EQ(sum, 12);
}

TEST(FilterView, StatelessBeginRecomputes) {
    TArray<int> a{1, 2, 3, 4, 5, 6};
    auto fv = views::filter(a, is_even);
    EXPECT_EQ(fv.front(), 2);
    EXPECT_EQ(fv.front(), 2); // same result, no cached state
}

TEST(FilterView, EmptyWhenNothingMatches) {
    TArray<int> odds{1, 3, 5};
    EXPECT_TRUE(views::filter(odds, is_even).empty());
}

TEST(FilterView, ComposesWithTransformOverUnreal) {
    TArray<int> a{1, 2, 3, 4, 5, 6};
    int sum = 0;
    for (int x : a | views::filter(is_even) | views::transform(doubler)) {
        sum += x;
    }
    EXPECT_EQ(sum, 24); // (2+4+6)*2
}

TEST(FilterView, StdBase) {
    std::vector<int> v{10, 11, 12};
    int sum = 0;
    for (int x : v | views::filter(is_even)) {
        sum += x;
    }
    EXPECT_EQ(sum, 22);
}

TEST(FilterView, ConstOverInputOnlyBase) {
    TArray<int> a{1, 2, 3, 4, 5, 6};
    const auto fv = a | views::as_input | views::filter(is_even);
    int sum = 0;
    for (int x : fv) {
        sum += x;
    }
    EXPECT_EQ(sum, 12);
}

TEST(FilterView, OverFilter) {
    TArray<int> a{1, 2, 3, 4, 5, 6, 7, 8};
    int sum = 0;
    for (int x : a | views::filter(is_even) | views::filter(over_three)) {
        sum += x;
    }
    EXPECT_EQ(sum, 18); // 4 + 6 + 8
}

TEST(FilterView, OverChunkBy) {
    std::vector<int> v{1, 2, 0, 3, 4, -1};
    int runs = 0;
    int sum = 0;
    for (auto run : v | views::chunk_by([](int l, int r) { return l <= r; }) | views::filter([](const auto& r) { return r.size() > 1; })) {
        ++runs;
        for (int x : run) {
            sum += x;
        }
    }
    EXPECT_EQ(runs, 2); // {1, 2} and {0, 3, 4}
    EXPECT_EQ(sum, 10);
}
