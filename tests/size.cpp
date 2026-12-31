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
#include <deque>
#include <forward_list>
#include <list>
#include <type_traits>
#include <vector>

SCENARIO("zip_view size() is available only when every component view is sized", "[size]")
{
  using vec_t        = std::vector<int>;
  using arr_t        = std::array<int, 3>;
  using deq_t        = std::deque<int>;
  using lst_t        = std::list<int>;
  using flst_t       = std::forward_list<int>;
  using c_array_ref  = int (&)[3];

  STATIC_REQUIRE(gst::detail::has_size<gst::ranges::zip_view<vec_t&, arr_t&>>::value);
  STATIC_REQUIRE(gst::detail::has_size<gst::ranges::zip_view<vec_t&, vec_t&>>::value);
  STATIC_REQUIRE(gst::detail::has_size<gst::ranges::zip_view<vec_t&, deq_t&>>::value);
  STATIC_REQUIRE(gst::detail::has_size<gst::ranges::zip_view<vec_t&, lst_t&>>::value);
  STATIC_REQUIRE(gst::detail::has_size<gst::ranges::zip_view<c_array_ref>>::value);
  STATIC_REQUIRE(!gst::detail::has_size<gst::ranges::zip_view<vec_t&, flst_t&>>::value);
  STATIC_REQUIRE(!gst::detail::has_size<gst::ranges::zip_view<flst_t&>>::value);
}

SCENARIO("zip_view size() returns the shortest sized component range", "[size]")
{
  GIVEN("a vector and a shorter list")
  {
    std::vector<int>  values = {1, 2, 3, 4};
    std::list<char>   chars  = {'a', 'b'};

    auto zipped = gst::ranges::views::zip(values, chars);

    THEN("size() reports the minimum length") { REQUIRE(zipped.size() == 2); }
  }

  GIVEN("a C array and a longer vector")
  {
    int              array[3] = {1, 2, 3};
    std::vector<int> values   = {4, 5, 6, 7};

    auto zipped = gst::ranges::views::zip(array, values);

    THEN("size() reports the C array extent") { REQUIRE(zipped.size() == 3); }
  }
}
