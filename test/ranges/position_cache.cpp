// The cached begin() of filter, chunk_by, drop and reverse: a distance from begin over a base
// whose iterator has arithmetic, an iterator over any other. Both configurations.
#include "CoreMinimal.h"

#include "zr/ranges.h"
#include "zr/unreal/ue_range_traits.h"

#include <deque>
#include <list>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

using namespace zr::ranges;

namespace {
constexpr int twice(int x) { return x * 2; }

struct counting_even {
    int* calls;
    bool operator()(int x) const {
        ++*calls;
        return x % 2 == 0;
    }
};

// The end of a zero-terminated array: random access, not common, no size.
struct counting_zero {
    int* compares = nullptr;
    friend bool operator==(const int* p, const counting_zero& s) {
        ++*s.compares;
        return *p == 0;
    }
};
using zero_terminated = subrange<const int*, counting_zero>;

static_assert(detail::offset_cacheable<ref_view<std::vector<int>>>);
static_assert(detail::offset_cacheable<ref_view<std::deque<int>>>);
static_assert(detail::offset_cacheable<transform_view<ref_view<std::vector<int>>, int (*)(int)>>);
static_assert(detail::offset_cacheable<zero_terminated>);
static_assert(!detail::offset_cacheable<ref_view<std::list<int>>>);
// The distance of iota_view<int> is wider than its iterator.
static_assert(!detail::offset_cacheable<iota_view<int>>);
// TArray's iterator has arithmetic in a shipping build only; the index iterator of a view over
// it, in every build.
static_assert(detail::offset_cacheable<ref_view<TArray<int>>> == !ZR_FAKE_UE_RANGED_FOR_CHECKS);
static_assert(detail::offset_cacheable<take_view<ref_view<TArray<int>>>>);

// Calls of the predicate by one begin() of a filter whose first match is 4.
template <class View> int calls_of_begin(View& view, int& calls) {
    calls = 0;
    EXPECT_EQ(*view.begin(), 4);
    return calls;
}

// [range.nonprop.cache]: a copy starts empty and a move empties both sides, however the
// position is kept.
template <class Container> void expect_non_propagating() {
    Container c{1, 3, 4, 5};
    int calls = 0;
    auto first = views::filter(c, counting_even{&calls});
    EXPECT_EQ(calls_of_begin(first, calls), 3);
    EXPECT_EQ(calls_of_begin(first, calls), 0);

    auto copy = first;
    EXPECT_EQ(calls_of_begin(copy, calls), 3);
    EXPECT_EQ(calls_of_begin(first, calls), 0);

    auto moved_to = std::move(first);
    EXPECT_EQ(calls_of_begin(moved_to, calls), 3);
    EXPECT_EQ(calls_of_begin(first, calls), 3);

    copy = moved_to;
    EXPECT_EQ(calls_of_begin(copy, calls), 3);
    EXPECT_EQ(calls_of_begin(moved_to, calls), 0);

    copy = std::move(moved_to);
    EXPECT_EQ(calls_of_begin(copy, calls), 3);
    EXPECT_EQ(calls_of_begin(moved_to, calls), 3);
}
} // namespace

TEST(PositionCache, OffsetDoesNotPropagate) { expect_non_propagating<std::vector<int>>(); }
TEST(PositionCache, IteratorDoesNotPropagate) { expect_non_propagating<std::list<int>>(); }

TEST(PositionCache, OffsetOverAdaptedBase) {
    std::deque<int> d{1, 3, 5, 6, 7};
    int calls = 0;
    auto f = d | views::transform(twice) | views::filter([&calls](int x) {
                 ++calls;
                 return x > 9;
             });
    EXPECT_EQ(*f.begin(), 10);
    const int after_first = calls;
    EXPECT_EQ(*f.begin(), 10);
    EXPECT_EQ(calls, after_first);

    TArray<int> a = {1, 3, 4, 5};
    auto g = a | views::take(3) | views::filter(counting_even{&calls});
    EXPECT_EQ(calls_of_begin(g, calls), 3);
    EXPECT_EQ(calls_of_begin(g, calls), 0);
}

// drop and reverse cache only over a base without a sized sentinel or a common end.
TEST(PositionCache, DropAndReverseOverUnsizedRandomAccess) {
    const int numbers[] = {1, 2, 3, 4, 0};
    int compares = 0;
    const zero_terminated base(numbers, counting_zero{&compares});

    drop_view dropped(base, 2);
    EXPECT_EQ(*dropped.begin(), 3);
    const int after_drop = compares;
    EXPECT_EQ(*dropped.begin(), 3);
    EXPECT_EQ(compares, after_drop);

    reverse_view reversed(base);
    EXPECT_EQ(*reversed.begin(), 4);
    const int after_reverse = compares;
    std::vector<int> seen;
    for (int x : reversed) {
        seen.push_back(x);
    }
    EXPECT_EQ(seen, (std::vector<int>{4, 3, 2, 1}));
    EXPECT_EQ(compares, after_reverse);

    auto copy = reversed;
    EXPECT_EQ(*copy.begin(), 4);
    EXPECT_GT(compares, after_reverse);
}
