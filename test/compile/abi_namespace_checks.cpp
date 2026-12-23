// Compile-only checks: version macros and the ABI namespace (zr/config.h).
#include "zr/ranges.h"

#include <cstddef>
#include <type_traits>
#include <utility>
#include <vector>

static_assert(ZR_VERSION_MAJOR == ZR_TEST_PROJECT_VERSION_MAJOR && ZR_VERSION_MINOR == ZR_TEST_PROJECT_VERSION_MINOR
                  && ZR_VERSION_PATCH == ZR_TEST_PROJECT_VERSION_PATCH,
              "zr/config.h and project(VERSION) disagree");

// Every entity lives in the inline namespace; the public names reach it.
static_assert(std::is_same_v<zr::ranges::ZR_ABI_NAMESPACE::empty_view<int>, zr::ranges::empty_view<int>>);
static_assert(std::is_same_v<decltype(zr::views::ZR_ABI_NAMESPACE::all), decltype(zr::ranges::views::all)>);
static_assert(std::is_same_v<zr::views::ZR_ABI_NAMESPACE::iota_fn, std::remove_cv_t<decltype(zr::views::iota)>>);
static_assert(std::is_same_v<zr::ranges::ZR_ABI_NAMESPACE::range_traits_impl<int>, zr::ranges::range_traits_impl<int>>);
static_assert(std::is_same_v<zr::ZR_ABI_NAMESPACE::basic_const_iterator<int*>, zr::basic_const_iterator<int*>>);

// The namespace of a name is the draft's with std replaced by zr, so one alias stands for both
// libraries: the iterator library is in zr, ranges::distance and the views are not.
namespace abi_checks {
namespace stl = zr;

static_assert(stl::input_or_output_iterator<int*> && stl::sentinel_for<const int*, int*>);
static_assert(stl::input_iterator<int*> && stl::forward_iterator<int*> && stl::bidirectional_iterator<int*>);
static_assert(stl::sized_sentinel_for<const int*, int*>);
static_assert(std::is_same_v<stl::iter_value_t<int*>, int> && std::is_same_v<stl::iter_reference_t<int*>, int&>);
static_assert(std::is_same_v<stl::iter_difference_t<int*>, std::ptrdiff_t>);
static_assert(std::is_same_v<stl::iter_rvalue_reference_t<int*>, int&&>);
static_assert(std::is_same_v<stl::iter_common_reference_t<int*>, int&>);
static_assert(std::is_same_v<stl::iter_const_reference_t<int*>, const int&>);
static_assert(std::is_same_v<stl::const_iterator<int*>, stl::basic_const_iterator<int*>>);
static_assert(std::is_same_v<stl::const_sentinel<int*>, stl::basic_const_iterator<int*>>);
static_assert(std::is_same_v<decltype(stl::make_const_iterator(std::declval<int*>())), stl::const_iterator<int*>>);
static_assert(std::is_same_v<decltype(stl::make_const_sentinel(std::declval<int*>())), stl::const_sentinel<int*>>);
static_assert(stl::indirectly_regular_unary_invocable<int (*)(int), int*> && stl::indirect_unary_predicate<bool (*)(int), int*>);
static_assert(stl::indirect_binary_predicate<bool (*)(int, int), int*, stl::projected<int*, int (*)(int)>>);
static_assert(stl::indirectly_comparable<int*, int*, bool (*)(int, int)> && stl::indirectly_swappable<int*>);
static_assert(std::is_same_v<stl::projected_value_t<int*, int (*)(int)>, int>);
static_assert(stl::ranges::distance(stl::views::iota(0, 3)) == 3);
} // namespace abi_checks

namespace abi_checks {
// ElementType: not a standard_range, so the std adapter does not compete.
struct user_range {
    using ElementType = int;
};
struct user_range_qualified : user_range {};
template <class T> struct user_template : user_range {};
} // namespace abi_checks

// User customizations name the public namespace only: reopening zr::ranges (explicit and
// partial specialization) and the qualified form.
namespace zr::ranges {
template <> struct range_traits_impl<abi_checks::user_range> {
    static constexpr range_category category = range_category::forward;
};
template <class T> struct range_traits_impl<abi_checks::user_template<T>> {
    static constexpr range_category category = range_category::forward;
};
} // namespace zr::ranges
template <> struct zr::ranges::range_traits_impl<abi_checks::user_range_qualified> {
    static constexpr zr::ranges::range_category category = zr::ranges::range_category::forward;
};

static_assert(zr::ranges::range_traits<abi_checks::user_range>::category == zr::ranges::range_category::forward);
static_assert(zr::ranges::range_traits<abi_checks::user_template<int>>::category == zr::ranges::range_category::forward);
static_assert(zr::ranges::range_traits<abi_checks::user_range_qualified>::category
              == zr::ranges::range_category::forward);
