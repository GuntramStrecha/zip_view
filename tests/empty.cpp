#include "zip_view.hpp"

#ifdef __clang__
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wunsafe-buffer-usage"
#include <catch2/catch_test_macros.hpp>
#pragma clang diagnostic pop
#else
#include <catch2/catch_test_macros.hpp>
#endif

#include <cstddef>
#include <iterator>
#include <ranges>
#include <tuple>
#include <type_traits>

SCENARIO("zero-argument views::zip() returns an empty zip view", "[empty]")
{
  GIVEN("a zero-argument zip view")
  {
    auto z = gst::ranges::views::zip();

    THEN("it is empty with zero size and begin equals end")
    {
      REQUIRE(z.empty());
      REQUIRE(z.size() == 0);
      REQUIRE(z.begin() == z.end());
      REQUIRE_FALSE(static_cast<bool>(z));
    }

    THEN("its iterator category and types match an empty tuple view")
    {
      using view_type = decltype(z);
      using iter_type = typename view_type::iterator;
      using traits    = std::iterator_traits<iter_type>;

      STATIC_REQUIRE(
        std::is_same<typename traits::iterator_category, std::random_access_iterator_tag>::value);
      STATIC_REQUIRE(std::is_same<typename traits::value_type, std::tuple<>>::value);
      STATIC_REQUIRE(std::is_same<typename traits::reference, std::tuple<>>::value);
      STATIC_REQUIRE(std::is_same<typename traits::pointer, void>::value);
      STATIC_REQUIRE(std::is_same<typename traits::difference_type, std::ptrdiff_t>::value);
      STATIC_REQUIRE(std::is_same<typename view_type::value_type, std::tuple<>>::value);
      STATIC_REQUIRE(std::is_same<typename view_type::reference, std::tuple<>>::value);
      STATIC_REQUIRE(std::random_access_iterator<iter_type>);
      STATIC_REQUIRE(std::ranges::random_access_range<view_type>);
    }

    THEN("its iterator supports random-access no-op operations")
    {
      auto it = z.begin();

      auto post_inc = it++;
      REQUIRE(post_inc == it);
      auto& pre_inc = ++it;
      REQUIRE(&pre_inc == &it);

      auto post_dec = it--;
      REQUIRE(post_dec == it);
      auto& pre_dec = --it;
      REQUIRE(&pre_dec == &it);

      REQUIRE((it + 2) == it);
      REQUIRE((it - 3) == it);
      REQUIRE((2 + it) == it);
      it += 5;
      it -= 7;
      REQUIRE(it == z.end());
      REQUIRE((it - z.end()) == 0);
      REQUIRE((*it) == std::tuple<>{});
      REQUIRE((it[4]) == std::tuple<>{});
      REQUIRE(it == z.end());
      REQUIRE_FALSE(it != z.end());
      REQUIRE_FALSE(it < z.end());
      REQUIRE_FALSE(it > z.end());
      REQUIRE(it <= z.end());
      REQUIRE(it >= z.end());
    }

    THEN("it matches zero-argument std::ranges::views::zip semantically")
    {
      auto std_z = std::ranges::views::zip();

      REQUIRE(z.empty() == std_z.empty());
      REQUIRE(z.size() == std_z.size());
      REQUIRE((z.begin() == z.end()) == (std_z.begin() == std_z.end()));
    }
  }
}
