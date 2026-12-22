// Compile-only checks: zr's input_iterator, forward_iterator, bidirectional_iterator and
// sized_sentinel_for ([iterator.concepts]) over std and Unreal iterators, and their agreement
// with the range concepts in every configuration. Built as an OBJECT library, never run.
#include "CoreMinimal.h"
#include "Containers/AnsiString.h"
#include "Containers/ChunkedArray.h"
#include "Containers/CompactSet.h"
#include "Containers/Deque.h"
#include "Containers/IndirectArray.h"
#include "Containers/List.h"
#include "Containers/RingBuffer.h"
#include "Containers/SortedMap.h"
#include "Containers/SortedSet.h"
#include "Containers/StaticArray.h"
#include "Containers/StridedView.h"
#include "Containers/Utf8String.h"

#include "zr/ranges.h"
#include "zr/unreal/ue_range_traits.h"

#include <forward_list>
#include <functional>
#include <istream>
#include <iterator>
#include <list>
#include <type_traits>
#include <utility>

namespace {
using namespace zr::ranges;

using istream_it = std::istream_iterator<int>;
using forward_list_it = std::forward_list<int>::iterator;
using set_it = iterator_t<TSet<int>>;
using list_it = iterator_t<TDoubleLinkedList<int>>;

// A std iterator gets the std answer: a single-pass one is not forward, although it is
// copy-constructible and has `==`.
static_assert(zr::input_iterator<istream_it> && !zr::forward_iterator<istream_it>);
static_assert(zr::forward_iterator<forward_list_it> && !zr::bidirectional_iterator<forward_list_it>);
static_assert(zr::bidirectional_iterator<std::list<int>::iterator> && zr::bidirectional_iterator<int*>);
static_assert(!zr::input_iterator<int> && !zr::forward_iterator<int>);

// A std::move_iterator, and a std::counted_iterator over it, follow the adapted iterator: their
// own iterator_concept is input before P2520R0, and std::move_iterator declares `--` over an
// iterator without one.
static_assert(zr::forward_iterator<std::move_iterator<forward_list_it>> && !zr::bidirectional_iterator<std::move_iterator<forward_list_it>>);
static_assert(zr::bidirectional_iterator<std::move_iterator<std::list<int>::iterator>>);
static_assert(zr::forward_iterator<std::counted_iterator<std::move_iterator<forward_list_it>>>);
static_assert(zr::input_iterator<std::move_iterator<istream_it>> && !zr::forward_iterator<std::move_iterator<istream_it>>);

// An Unreal iterator declares no category: forward when it is copy-constructible and has `==` or
// `!=`, bidirectional with a prefix `--`. TDeque's `--` is declared and ill-formed.
static_assert(zr::forward_iterator<set_it> && !zr::bidirectional_iterator<set_it>);
static_assert(zr::bidirectional_iterator<list_it> && zr::bidirectional_iterator<iterator_t<TRingBuffer<int>>>);
static_assert(zr::forward_iterator<iterator_t<TDeque<int>>> && !zr::bidirectional_iterator<iterator_t<TDeque<int>>>);
// TArray's: a T*, the checked class, and from UE 5.8 a readable_output_shaped one.
static_assert(zr::bidirectional_iterator<iterator_t<TArray<int>>>);

// One chain: each concept subsumes the one before.
template <class I> struct refinement : std::integral_constant<int, -1> {};
template <zr::input_iterator I> struct refinement<I> : std::integral_constant<int, 0> {};
template <zr::forward_iterator I> struct refinement<I> : std::integral_constant<int, 1> {};
template <zr::bidirectional_iterator I> struct refinement<I> : std::integral_constant<int, 2> {};
static_assert(refinement<int>::value == -1 && refinement<istream_it>::value == 0 && refinement<set_it>::value == 1 && refinement<list_it>::value == 2);

// [range.refinements]: the iterator of a forward_range models forward_iterator, and that of a
// bidirectional_range models bidirectional_iterator if it decrements at all.
template <class R>
constexpr bool iterator_matches_one =
    range<R> && (!forward_range<R> || zr::forward_iterator<iterator_t<R>>) && (!detail::base_decrementable<R> || zr::bidirectional_iterator<iterator_t<R>>);

template <class R>
concept const_iterable = range<const R>;

template <class R> constexpr bool iterator_matches() {
    if constexpr (const_iterable<R>) {
        return iterator_matches_one<R> && iterator_matches_one<const R>;
    } else {
        return iterator_matches_one<R>;
    }
}

template <class... Rs> constexpr bool iterators_match = (iterator_matches<Rs>() && ...);

struct FNode : TIntrusiveLinkedList<FNode> {};

static_assert(iterators_match<TArray<int>, TArrayView<int>, TStaticArray<int, 4>, TStaticArray<int, 4, 64>, FString, FAnsiString, FUtf8String, FStringView>);
static_assert(iterators_match<TDeque<int>, TChunkedArray<int>, TIndirectArray<int>, TRingBuffer<int>, TStridedView<int>, TDoubleLinkedList<int>>);
static_assert(iterators_match<TSparseArray<int>, TSet<int>, TSparseSet<int>, TCompactSet<int>, TSortedSet<int>, TLinkedList<int>, FNode>);
static_assert(iterators_match<TMap<int, int>, TMultiMap<int, int>, TSparseMap<int, int>, TCompactMap<int, int>, TSparseMultiMap<int, int>,
                              TCompactMultiMap<int, int>, TSortedMap<int, int>>);
#if ZR_FAKE_UE_VERSION >= 504 // TBitArray is a range from UE 5.4
static_assert(iterators_match<TBitArray<>>);
#endif

// range_traits classify by operator[] Unreal containers whose iterators only increment: their
// iterator, and that of a view stepping it, is forward.
static_assert(random_access_range<TDeque<int>> && !zr::bidirectional_iterator<iterator_t<TDeque<int>>>);
static_assert(random_access_range<TChunkedArray<int>> && !zr::bidirectional_iterator<iterator_t<TChunkedArray<int>>>);

struct always {
    template <class... Ts> constexpr bool operator()(const Ts&...) const { return true; }
};

template <class R>
concept reversible = requires(R& r) { views::reverse(r); };

template <class R> constexpr bool reversed_matches() {
    if constexpr (reversible<R>) {
        return iterator_matches<decltype(views::reverse(std::declval<R&>()))>();
    } else {
        return true;
    }
}

// as_rvalue_view over a view: a std::move_iterator where the view's iterator is
// default-initializable, a detail::relaxed_move_iterator otherwise.
template <class... Vs> constexpr bool rvalues_match = ((iterator_matches<as_rvalue_view<Vs>>() && reversed_matches<as_rvalue_view<Vs>>()) && ...);

// The views over R.
template <class R> constexpr bool views_match() {
    using V = views::all_t<R&>;
    return iterators_match<V, subrange<iterator_t<R>, sentinel_t<R>>, filter_view<V, always>, transform_view<V, std::identity>, take_view<V>,
                           drop_view<V>, enumerate_view<V>, chunk_by_view<V, always>, as_rvalue_view<V>, zip_view<V, V>,
                           cartesian_product_view<V, V>, concat_view<V, V>> &&
           rvalues_match<filter_view<V, always>, transform_view<V, std::identity>, enumerate_view<V>, chunk_by_view<V, always>, zip_view<V, V>,
                         cartesian_product_view<V, V>> &&
           reversed_matches<R>();
}

static_assert(views_match<std::forward_list<int>>() && views_match<std::list<int>>());
static_assert(views_match<TArray<int>>() && views_match<TSet<int>>() && views_match<TSortedMap<int, int>>());
static_assert(views_match<TDoubleLinkedList<int>>() && views_match<TRingBuffer<int>>());
static_assert(views_match<TDeque<int>>() && views_match<TChunkedArray<int>>() && views_match<TStridedView<int>>());
static_assert(iterators_match<keys_view<views::all_t<TMap<int, int>&>>, join_view<views::all_t<TArray<TSet<int>>&>>,
                              join_view<views::all_t<TDoubleLinkedList<TArray<int>>&>>>);

// take_view's std::counted_iterator over as_rvalue_view's std::move_iterator.
static_assert(iterators_match<take_view<as_rvalue_view<views::all_t<std::forward_list<int>&>>>>);

// A view's iterator over TDoubleLinkedList is not default-initializable.
using list_transform = transform_view<views::all_t<TDoubleLinkedList<int>&>, std::identity>;
using rvalue_transform = as_rvalue_view<list_transform>;
static_assert(std::same_as<iterator_t<rvalue_transform>, detail::relaxed_move_iterator<iterator_t<list_transform>>>);
static_assert(!std::default_initializable<iterator_t<rvalue_transform>> && zr::bidirectional_iterator<iterator_t<rvalue_transform>>);

// The std::move_iterator over a view's iterator has no `--` where the base iterator has none.
using rvalue_filter = as_rvalue_view<filter_view<views::all_t<TStridedView<int>&>, always>>;
static_assert(bidirectional_range<rvalue_filter> && !detail::prefix_decrementable<iterator_t<rvalue_filter>> && !reversible<rvalue_filter>);

// [counted.iterator], [move.iterators] over an Unreal iterator derive iterator_concept from the
// concepts above.
template <class I> using counted_concept = typename detail::relaxed_counted_iterator<I>::iterator_concept;
template <class I> using moved_concept = typename detail::relaxed_move_iterator<I>::iterator_concept;
static_assert(std::is_same_v<counted_concept<set_it>, std::forward_iterator_tag> && std::is_same_v<moved_concept<set_it>, std::forward_iterator_tag>);
static_assert(std::is_same_v<counted_concept<list_it>, std::bidirectional_iterator_tag> &&
              std::is_same_v<moved_concept<list_it>, std::bidirectional_iterator_tag>);
static_assert(std::is_same_v<counted_concept<istream_it>, std::input_iterator_tag> && std::is_same_v<moved_concept<istream_it>, std::input_iterator_tag>);

// as_rvalue over a single-pass zip, whose iterator is not a std::input_iterator in C++20 (a
// tuple proxy): input.
using single_pass_zip = zip_view<subrange<istream_it>>;
static_assert(std::is_same_v<iterator_t<as_rvalue_view<single_pass_zip>>::iterator_concept, std::input_iterator_tag>);

// [iterator.concept.sizedsentinel]: the std answer for std iterators; default_sentinel_t against
// the counted iterator of an Unreal one.
static_assert(zr::sized_sentinel_for<const int*, int*> && !zr::sized_sentinel_for<std::list<int>::iterator, std::list<int>::iterator>);
static_assert(zr::sized_sentinel_for<std::default_sentinel_t, detail::relaxed_counted_iterator<set_it>>);
static_assert(!zr::sized_sentinel_for<set_it, set_it>);
} // namespace
