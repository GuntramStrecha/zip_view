#include "zip_view.hpp"

#ifdef __clang__
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wunsafe-buffer-usage"
#include <catch2/catch_test_macros.hpp>
#pragma clang diagnostic pop
#else
#include <catch2/catch_test_macros.hpp>
#endif

#include <array>
#include <forward_list>
#include <iterator>
#include <list>
#include <ranges>
#include <tuple>
#include <type_traits>
#include <vector>

namespace
{
struct sentinel
{};

struct non_common_range
{
  [[maybe_unused]] auto begin() -> int* { return data; }
  [[maybe_unused]] auto end() -> sentinel { return sentinel{}; }

private:
  int data[3] = {1, 2, 3};
};

template <typename T, typename = void>
struct has_range_size : std::false_type
{};
template <typename T>
struct has_range_size<
  T,
  gst::detail::void_t<decltype(gst::detail::range_size(std::declval<T const&>()))>> : std::true_type
{};

struct non_swappable
{
  non_swappable()                                = default;
  non_swappable(non_swappable const&)            = delete;
  non_swappable& operator=(non_swappable const&) = delete;
};

struct non_swappable_iterator
{
  [[maybe_unused]] auto operator*() const -> non_swappable&
  {
    static non_swappable value;
    return value;
  }
};
} // namespace

TEST_CASE("range and container detection traits classify types", "[traits]")
{
  STATIC_REQUIRE(gst::detail::has_begin_end<std::vector<int>>::value);
  STATIC_REQUIRE(!gst::detail::has_begin_end<int>::value);
  STATIC_REQUIRE(gst::detail::has_begin_end<int[3]>::value);

  STATIC_REQUIRE(gst::detail::has_const_begin_end<std::vector<int>>::value);
  STATIC_REQUIRE(!gst::detail::has_const_begin_end<int>::value);

  STATIC_REQUIRE(gst::detail::has_member_size<std::vector<int>>::value);
  STATIC_REQUIRE(gst::detail::has_member_size<std::list<int>>::value);
  STATIC_REQUIRE(!gst::detail::has_member_size<std::forward_list<int>>::value);

  STATIC_REQUIRE(gst::detail::is_c_array<int[3]>::value);
  STATIC_REQUIRE(!gst::detail::is_c_array<int*>::value);
  STATIC_REQUIRE(!gst::detail::is_c_array<std::vector<int>>::value);

  STATIC_REQUIRE(std::is_same<gst::detail::void_t<int, double>, void>::value);
  STATIC_REQUIRE(gst::detail::all_true<>::value);
  STATIC_REQUIRE(gst::detail::all_true<true, true>::value);
  STATIC_REQUIRE(!gst::detail::all_true<true, false>::value);
}

TEST_CASE("is_view_storable accepts range lvalues and movable range rvalues", "[traits]")
{
  STATIC_REQUIRE(gst::detail::is_view_storable<std::vector<int>&>::value);
  STATIC_REQUIRE(gst::detail::is_view_storable<std::vector<int> const&>::value);
  STATIC_REQUIRE(gst::detail::is_view_storable<std::vector<int>>::value);

  using array_lvalue = int(&)[3];
  STATIC_REQUIRE(gst::detail::is_view_storable<array_lvalue>::value);

  STATIC_REQUIRE(!gst::detail::is_view_storable<int>::value);
  STATIC_REQUIRE(!gst::detail::is_view_storable<int&>::value);
}

TEST_CASE("category predicates order standard iterator tags", "[traits]")
{
  STATIC_REQUIRE(gst::detail::is_at_least_input<std::input_iterator_tag>::value);
  STATIC_REQUIRE(!gst::detail::is_at_least_input<std::output_iterator_tag>::value);
  STATIC_REQUIRE(!gst::detail::is_at_least_forward<std::input_iterator_tag>::value);
  STATIC_REQUIRE(gst::detail::is_at_least_forward<std::forward_iterator_tag>::value);
  STATIC_REQUIRE(!gst::detail::is_at_least_bidirectional<std::forward_iterator_tag>::value);
  STATIC_REQUIRE(gst::detail::is_at_least_bidirectional<std::bidirectional_iterator_tag>::value);
  STATIC_REQUIRE(!gst::detail::is_at_least_random_access<std::bidirectional_iterator_tag>::value);
  STATIC_REQUIRE(gst::detail::is_at_least_random_access<std::random_access_iterator_tag>::value);
}

TEST_CASE("zip_iterator_category keeps the weakest category", "[traits]")
{
  using gst::detail::zip_iterator_category;
  // iota_view::iterator is private in libc++, so name it through iterator_t.
  using iota_it = std::ranges::iterator_t<std::ranges::iota_view<int, int>>;

  STATIC_REQUIRE(
    std::is_same<zip_iterator_category<int*, int*>, std::random_access_iterator_tag>::value);
  STATIC_REQUIRE(std::is_same<zip_iterator_category<int*, std::list<int>::iterator>,
                              std::bidirectional_iterator_tag>::value);
  STATIC_REQUIRE(
    std::is_same<zip_iterator_category<std::list<int>::iterator, std::forward_list<int>::iterator>,
                 std::forward_iterator_tag>::value);
  STATIC_REQUIRE(
    std::is_same<zip_iterator_category<std::istream_iterator<int>, std::istream_iterator<int>>,
                 std::input_iterator_tag>::value);
  STATIC_REQUIRE(std::is_same<zip_iterator_category<int*, std::forward_list<int>::iterator>,
                              std::forward_iterator_tag>::value);

  // iota iterators declare iterator_concept = random_access_iterator_tag while
  // their legacy iterator_category is input_iterator_tag: the concept wins.
  STATIC_REQUIRE(
    std::is_same<zip_iterator_category<iota_it, iota_it>, std::random_access_iterator_tag>::value);
  STATIC_REQUIRE(
    std::is_same<zip_iterator_category<iota_it, int*>, std::random_access_iterator_tag>::value);
  STATIC_REQUIRE(std::is_same<zip_iterator_category<iota_it, std::list<int>::iterator>,
                              std::bidirectional_iterator_tag>::value);
  STATIC_REQUIRE(std::is_same<zip_iterator_category<std::istream_iterator<int>, iota_it>,
                              std::input_iterator_tag>::value);
}

TEST_CASE("zip_use_cheap_end prefers iterator_concept over iterator_category", "[traits]")
{
  using iota_view = std::ranges::iota_view<int, int>;
  using iota_it   = std::ranges::iterator_t<iota_view>;

  STATIC_REQUIRE(gst::detail::zip_use_cheap_end<iota_view, iota_view>::value);
  STATIC_REQUIRE(gst::detail::zip_use_cheap_end<iota_view, std::array<int, 3>>::value);
  STATIC_REQUIRE(!gst::detail::zip_use_cheap_end<iota_view, std::list<int>>::value);
  STATIC_REQUIRE(!gst::detail::zip_use_cheap_end<iota_view, non_common_range>::value);

  STATIC_REQUIRE(gst::detail::all_random_access_iters<std::tuple<iota_it, int*>>::value);
  STATIC_REQUIRE(
    !gst::detail::all_random_access_iters<std::tuple<iota_it, std::list<int>::iterator>>::value);
}

TEST_CASE("is_sized_view looks through the view to its container", "[traits]")
{
  using gst::detail::is_sized_view;
  using gst::detail::owning_view;
  using gst::detail::ref_view;

  STATIC_REQUIRE(is_sized_view<ref_view<std::vector<int>>>::value);
  STATIC_REQUIRE(is_sized_view<ref_view<std::list<int>>>::value);
  STATIC_REQUIRE(!is_sized_view<ref_view<std::forward_list<int>>>::value);
  STATIC_REQUIRE(is_sized_view<ref_view<int[3]>>::value);
  STATIC_REQUIRE(is_sized_view<owning_view<std::array<int, 3>>>::value);
  STATIC_REQUIRE(!is_sized_view<owning_view<std::forward_list<int>>>::value);
}

TEST_CASE("range_size handles arrays and sized containers", "[traits]")
{
  int const data[4] = {1, 2, 3, 4};
  REQUIRE(gst::detail::range_size(data) == 4U);

  std::vector<int> const vec = {1, 2, 3};
  REQUIRE(gst::detail::range_size(vec) == 3U);

  std::array<int, 2> const arr = {1, 2};
  REQUIRE(gst::detail::range_size(arr) == 2U);

  STATIC_REQUIRE(has_range_size<std::vector<int>>::value);
  STATIC_REQUIRE(has_range_size<int[3]>::value);
  STATIC_REQUIRE(!has_range_size<std::forward_list<int>>::value);
  STATIC_REQUIRE(!has_range_size<int>::value);
}

TEST_CASE("is_common_range compares begin and end types", "[traits]")
{
  using gst::detail::is_common_range;
  using gst::detail::ref_view;

  STATIC_REQUIRE(is_common_range<ref_view<std::vector<int>>>::value);
  STATIC_REQUIRE(!is_common_range<ref_view<non_common_range>>::value);
  STATIC_REQUIRE(is_common_range<int[3]>::value);
  STATIC_REQUIRE(!is_common_range<int>::value);
}

TEST_CASE("is_swappable_iter requires dereferenceable swappable elements", "[traits]")
{
  STATIC_REQUIRE(gst::detail::is_swappable_iter<int*>::value);
  STATIC_REQUIRE(gst::detail::is_swappable_iter<std::vector<int>::iterator>::value);
  STATIC_REQUIRE(gst::detail::is_swappable_iter<std::vector<bool>::iterator>::value);
  STATIC_REQUIRE(gst::detail::is_swappable_iter<std::list<int>::iterator>::value);

  STATIC_REQUIRE(!gst::detail::is_swappable_iter<std::vector<int>::const_iterator>::value);
  STATIC_REQUIRE(!gst::detail::is_swappable_iter<std::istream_iterator<int>>::value);
  STATIC_REQUIRE(!gst::detail::is_swappable_iter<int>::value);
  STATIC_REQUIRE(!gst::detail::is_swappable_iter<non_swappable_iterator>::value);
}
