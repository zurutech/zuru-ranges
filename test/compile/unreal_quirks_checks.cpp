// Compile-only checks for the fake-unreal quirks. Built in both iterator configurations: every
// unconditional assertion is also a configuration-independence check.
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

#include "zr/ranges/range_concepts.h"
#include "zr/ranges/to.h"
#include "zr/ranges/views/enumerate_view.h"
#include "zr/ranges/views/filter_view.h"
#include "zr/ranges/views/maybe_view.h"
#include "zr/ranges/views/reverse_view.h"
#include "zr/ranges/views/subrange.h"
#include "zr/ranges/views/transform_view.h"
#include "zr/ranges/views/zip_view.h"
#include "zr/unreal/ue_range_traits.h"

#include <cstddef>
#include <functional>
#include <iterator>
#include <map>
#include <memory>
#include <optional>
#include <type_traits>
#include <utility>
#include <vector>

namespace {
using namespace zr::ranges;

struct FNode : TIntrusiveLinkedList<FNode> {};

// Not a standard_range (ElementType) and no trait.
struct FTraitless {
    using ElementType = int;
    TArray<int> Items;
    auto begin() { return Items.begin(); }
    auto end() { return Items.end(); }
};

template <class I> constexpr bool const_dereferenceable = requires(const I& it) { *it; };

template <class R, range_category Category, bool Sized>
constexpr bool classified_as = range<R> && detail::category_of<R>() == Category && sized_range<R> == Sized;

// Config-dependent iterator types and shapes...
#if ZR_FAKE_UE_RANGED_FOR_CHECKS
static_assert(!std::is_pointer_v<iterator_t<TSortedSet<int>>>);
static_assert(!std::is_pointer_v<iterator_t<TCompactSet<int>>>);
static_assert(!std::is_pointer_v<iterator_t<FAnsiString>>);
#if ZR_FAKE_UE_VERSION >= 508 // the checked iterator is assignable from UE 5.8
static_assert(std::is_copy_assignable_v<iterator_t<TIndirectArray<int>>>);
#else
static_assert(!std::is_copy_assignable_v<iterator_t<TIndirectArray<int>>>);
#endif
#else
static_assert(std::is_pointer_v<iterator_t<TSortedSet<int>>>);
static_assert(std::is_pointer_v<iterator_t<TCompactSet<int>>>);
static_assert(std::is_pointer_v<iterator_t<FAnsiString>>);
static_assert(std::is_copy_assignable_v<iterator_t<TIndirectArray<int>>>);
#endif

// ...the classification does not.
static_assert(classified_as<TArray<int>, range_category::contiguous, true>);
static_assert(classified_as<TArrayView<int>, range_category::contiguous, true>);
static_assert(classified_as<TStaticArray<int, 4>, range_category::contiguous, true>);
static_assert(classified_as<TStaticArray<int, 4, 64>, range_category::random_access, true>); // padded elements
static_assert(classified_as<FString, range_category::contiguous, true>);
static_assert(classified_as<FAnsiString, range_category::contiguous, true>);
static_assert(classified_as<FUtf8String, range_category::contiguous, true>);
static_assert(classified_as<FStringView, range_category::contiguous, true>);
static_assert(classified_as<TChunkedArray<int>, range_category::random_access, true>);
static_assert(classified_as<TIndirectArray<int>, range_category::random_access, true>);
static_assert(classified_as<TRingBuffer<int>, range_category::random_access, true>);
static_assert(classified_as<TStridedView<int>, range_category::random_access, true>);
#if ZR_FAKE_UE_VERSION >= 504 // TBitArray is a range from UE 5.4
static_assert(classified_as<TBitArray<>, range_category::random_access, true>);
#endif
static_assert(classified_as<TDoubleLinkedList<int>, range_category::bidirectional, true>);
static_assert(classified_as<TSparseArray<int>, range_category::forward, true>);
static_assert(classified_as<TSet<int>, range_category::forward, true>);
static_assert(classified_as<TSparseSet<int>, range_category::forward, true>);
static_assert(classified_as<TCompactSet<int>, range_category::forward, true>);
static_assert(classified_as<TSparseMap<int, int>, range_category::forward, true>);
static_assert(classified_as<TCompactMap<int, int>, range_category::forward, true>);
static_assert(classified_as<TSparseMultiMap<int, int>, range_category::forward, true>);
static_assert(classified_as<TCompactMultiMap<int, int>, range_category::forward, true>);
static_assert(classified_as<TSortedSet<int>, range_category::forward, true>);
static_assert(classified_as<TMap<int, int>, range_category::forward, true>);
static_assert(classified_as<TMultiMap<int, int>, range_category::forward, true>);
static_assert(classified_as<TSortedMap<int, int>, range_category::forward, true>);
static_assert(classified_as<TLinkedList<int>, range_category::forward, false>);
static_assert(classified_as<FNode, range_category::forward, false>);

// Iterator shapes accepted: `++i` not yielding I& (TSparseArray: base class; TChunkedArray:
// void), hidden-friend begin/end ([range.access.begin] ADL branch), non-const operator*.
static_assert(!std::is_same_v<decltype(++std::declval<iterator_t<TSparseArray<int>>&>()), iterator_t<TSparseArray<int>>&>);
static_assert(std::is_void_v<decltype(++std::declval<iterator_t<TChunkedArray<int>>&>())>);
static_assert(!const_dereferenceable<iterator_t<TStridedView<int>>>);
static_assert(range<filter_view<views::all_t<TStridedView<int>&>, bool (*)(int)>>);

// No ElementType, forwards TArray's ranged-for iterator: a standard_range in Shipping only;
// classified identically in both configurations.
struct FPolygon {
    TArray<int> Points;
    auto begin() { return Points.begin(); }
    auto end() { return Points.end(); }
    auto begin() const { return Points.begin(); }
    auto end() const { return Points.end(); }
};
#if ZR_FAKE_UE_VERSION >= 507 || !ZR_FAKE_UE_RANGED_FOR_CHECKS // the checked iterator's operator-> (UE 5.7)
static_assert(classified_as<FPolygon, range_category::contiguous, true>);
static_assert(contiguous_range<const FPolygon>);
static_assert(std::is_same_v<range_size_t<FPolygon>, std::size_t>);
#else
static_assert(classified_as<FPolygon, range_category::bidirectional, false>);
#endif

// UE 5.8's checked iterator is a std::input_or_output_iterator without value_type, the shape of
// std's output iterators: only the Unreal one is readable_output_shaped, hence an input iterator.
using array_iterator = iterator_t<TArray<int>>;
#if ZR_FAKE_UE_RANGED_FOR_CHECKS && ZR_FAKE_UE_VERSION >= 508
static_assert(std::input_or_output_iterator<array_iterator> && !std::indirectly_readable<array_iterator>);
static_assert(detail::readable_output_shaped<array_iterator>::value);
#else
static_assert(!detail::readable_output_shaped<array_iterator>::value);
#endif
static_assert(detail::relaxed_input_iterator<array_iterator>);
static_assert(!detail::readable_output_shaped<std::back_insert_iterator<std::vector<int>>>::value);
static_assert(!detail::relaxed_input_iterator<std::back_insert_iterator<std::vector<int>>>);
static_assert(!detail::relaxed_input_iterator<std::ostream_iterator<int>>);

// A view over TArray never declares the output_iterator_tag std::iterator_traits synthesizes for
// the 5.8 checked iterator.
template <class I>
concept declares_output_category = requires {
    typename I::iterator_category;
    requires std::is_same_v<typename I::iterator_category, std::output_iterator_tag>;
};
static_assert(!declares_output_category<iterator_t<filter_view<views::all_t<TArray<int>&>, bool (*)(int)>>>);
static_assert(!declares_output_category<iterator_t<transform_view<views::all_t<TArray<int>&>, int (*)(int)>>>);

// subrange over non-assignable iterators is still a view in both configurations.
static_assert(view<subrange<iterator_t<TArray<int>>>>);
static_assert(view<subrange<iterator_t<TIndirectArray<int>>>>);
static_assert(view<subrange<iterator_t<TSet<int>>>>);

// Views over a trait-less base are input ranges ([range.refinements]).
using traitless_ref = views::all_t<FTraitless&>;
static_assert(range<FTraitless> && !forward_range<FTraitless>);
static_assert(!forward_range<filter_view<traitless_ref, bool (*)(int)>>);
static_assert(!forward_range<transform_view<traitless_ref, int (*)(int)>>);
static_assert(!forward_range<enumerate_view<traitless_ref>>);
static_assert(!forward_range<zip_view<traitless_ref, views::all_t<TArray<int>&>>>);

// Set/map iterators are never assignable.
static_assert(!std::is_copy_assignable_v<iterator_t<TSet<int>>>);
static_assert(!std::is_copy_assignable_v<iterator_t<TMap<int, int>>>);

// P1255R14 [range.nullable.view]/3: contextual bool, operator*.
static_assert(can_maybe_view<TArray<int*>>);
static_assert(can_maybe_view<TArray<TOptional<int>>>);
static_assert(can_maybe_view<TArray<TSharedPtr<int>>>);
static_assert(can_maybe_view<std::vector<std::optional<int>>>);
static_assert(can_maybe_view<std::vector<std::unique_ptr<int>>>);
static_assert(!can_maybe_view<TArray<int>>);
static_assert(!can_maybe_view<std::vector<bool>>);
static_assert(!can_maybe_view<TArray<TSharedRef<int>>>); // never null: no operator bool

// Bit arrays yield proxy classes, FConstBitReference when const; the value type is bool.
#if ZR_FAKE_UE_VERSION >= 504 // TBitArray is a range from UE 5.4
static_assert(std::is_same_v<range_reference_t<TBitArray<>>, FBitReference>);
static_assert(std::is_same_v<range_reference_t<const TBitArray<>>, FConstBitReference>);
static_assert(std::is_same_v<range_value_t<TBitArray<>>, bool> && std::is_same_v<range_value_t<const TBitArray<>>, bool>);
#else
static_assert(!range<TBitArray<>>);
#endif

// TDeque's iterator declares `--` over a base without Decrement: not decrementable, so views over
// a TDeque decrement only by position.
template <class R>
concept reversible = requires(R& r) { r | views::reverse; };
static_assert(!detail::prefix_decrementable<iterator_t<TDeque<int>>> && !detail::prefix_decrementable<iterator_t<const TDeque<int>>>);
static_assert(detail::prefix_decrementable<iterator_t<TRingBuffer<int>>>);
static_assert(reversible<TDeque<int>> && reversible<decltype(std::declval<TDeque<int>&>() | views::transform(std::negate<>{}))>);
static_assert(!reversible<decltype(std::declval<TDeque<int>&>() | views::filter(std::identity{}))>);

// zip over Unreal arrays is common and random access in both configurations (index iteration in
// debug), as take over them; the base iterator decides nothing beyond the iterator tags.
using zip_arrays = zip_view<views::all_t<TArray<int>&>, views::all_t<TArray<int>&>>;
static_assert(common_range<zip_arrays> && random_access_range<zip_arrays> && sized_range<zip_arrays>);
static_assert(detail::index_iterable<TDeque<int>> && detail::index_iterable<TRingBuffer<int>> && detail::index_iterable<TChunkedArray<int>>);

// ranges::to<C>(): the Unreal templates that opt in deduce from the value type...
template <template <class...> class C, class R, class... Args> using deduced_to = typename decltype(detail::deduce_to<C, R, Args...>())::type;
using std_ints = std::vector<int>&;
static_assert(std::is_same_v<deduced_to<TArray, std_ints>, TArray<int>>);
static_assert(std::is_same_v<deduced_to<TArray64, std_ints>, TArray<int, FDefaultAllocator64>>); // an alias template
static_assert(std::is_same_v<deduced_to<TSet, std_ints>, TSet<int>>);
static_assert(std::is_same_v<deduced_to<TSparseSet, std_ints>, TSparseSet<int>>);
static_assert(std::is_same_v<deduced_to<TCompactSet, std_ints>, TCompactSet<int>>);
static_assert(std::is_same_v<deduced_to<TSortedSet, std_ints>, TSortedSet<int>>);
static_assert(std::is_same_v<deduced_to<TDeque, std_ints>, TDeque<int>>);
static_assert(std::is_same_v<deduced_to<TRingBuffer, std_ints>, TRingBuffer<int>>);
static_assert(std::is_same_v<deduced_to<TSparseArray, std_ints>, TSparseArray<int>>);
static_assert(std::is_same_v<deduced_to<TArray, filter_view<views::all_t<TSet<int>&>, bool (*)(int)>>, TArray<int>>);
#if ZR_FAKE_UE_VERSION >= 504 // TBitArray is a range from UE 5.4
static_assert(std::is_same_v<deduced_to<TArray, TBitArray<>&>, TArray<bool>>);
#endif
// ...or from the key and mapped types of a pair-like one (std::pair, TPair, a zip element),
// cv-unqualified; a sequence keeps the pair.
using std_pairs = std::map<int, long>&;
static_assert(std::is_same_v<deduced_to<TMap, std_pairs>, TMap<int, long>>);
static_assert(std::is_same_v<deduced_to<TMultiMap, std_pairs>, TMultiMap<int, long>>);
static_assert(std::is_same_v<deduced_to<TSparseMap, std_pairs>, TSparseMap<int, long>>);
static_assert(std::is_same_v<deduced_to<TCompactMap, std_pairs>, TCompactMap<int, long>>);
static_assert(std::is_same_v<deduced_to<TSparseMultiMap, std_pairs>, TSparseMultiMap<int, long>>);
static_assert(std::is_same_v<deduced_to<TCompactMultiMap, std_pairs>, TCompactMultiMap<int, long>>);
static_assert(std::is_same_v<deduced_to<TSortedMap, std_pairs>, TSortedMap<int, long>>);
static_assert(std::is_same_v<deduced_to<TSortedMap, TMap<int, long>&>, TSortedMap<int, long>>);
static_assert(std::is_same_v<deduced_to<TMap, zip_view<views::all_t<TArray<int>&>, views::all_t<std::vector<long>&>>>, TMap<int, long>>);
static_assert(std::is_same_v<deduced_to<TArray, std_pairs>, TArray<std::pair<const int, long>>>);
static_assert(!detail::deducible_to<TMap, std_ints>);
// The bullets of DEDUCE_EXPR come first: a copy keeps the allocator, the set's guide (UE 5.5)
// and the fallback give one type. No fallback with constructor arguments.
static_assert(std::is_same_v<deduced_to<TArray, TArray64<int>&>, TArray64<int>>);
static_assert(std::is_same_v<deduced_to<TSet, TArray<int>&>, TSet<int>>);
static_assert(!detail::deducible_to<TArray, std_ints, int>);
// TArray is constructible from any TArrayView: so is the TArray<TArrayView<int>> cl.exe deduces
// through the initializer_list constructor.
static_assert(std::is_same_v<deduced_to<TArray, TArrayView<int>&>, TArray<int>>);
static_assert(std::is_same_v<deduced_to<TArray, TConstArrayView<int>>, TArray<int>>);
// Not opted in: views, TIndirectArray (owns pointers), TDoubleLinkedList (no Add), TBitArray
// (its only parameter is the allocator).
static_assert(!detail::deducible_to<TArrayView, std_ints> && !detail::deducible_to<TStridedView, std_ints>);
static_assert(!detail::deducible_to<TIndirectArray, std_ints> && !detail::deducible_to<TDoubleLinkedList, std_ints>);
static_assert(!detail::deducible_to<TBitArray, std::vector<bool>&>);
} // namespace
