#include "zip_view.hpp"

#ifdef __clang__
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wunsafe-buffer-usage"
#include <catch2/catch_test_macros.hpp>
#pragma clang diagnostic pop
#else
#include <catch2/catch_test_macros.hpp>
#endif

#include <algorithm>
#include <iterator>
#include <tuple>
#include <utility>
#include <vector>

SCENARIO("zip_view iterators expose an assignable proxy reference", "[proxy]")
{
  GIVEN("two zipped vectors")
  {
    std::vector<int> keys   = {3, 1, 2};
    std::vector<int> values = {30, 10, 20};
    auto             zipped = gst::ranges::views::zip(keys, values);

    WHEN("std::sort is called with a comparator")
    {
      std::sort(zipped.begin(),
                zipped.end(),
                [](auto a, auto b) { return std::get<0>(a) < std::get<0>(b); });

      THEN("both vectors are reordered together")
      {
        REQUIRE(keys == std::vector<int>{1, 2, 3});
        REQUIRE(values == std::vector<int>{10, 20, 30});
      }
    }
  }

  GIVEN("two zipped vectors for stable sorting")
  {
    std::vector<int>  keys   = {2, 1, 2, 1};
    std::vector<char> tags   = {'a', 'b', 'c', 'd'};
    auto              zipped = gst::ranges::views::zip(keys, tags);

    WHEN("std::stable_sort is called with a comparator")
    {
      std::stable_sort(zipped.begin(),
                       zipped.end(),
                       [](auto a, auto b) { return std::get<0>(a) < std::get<0>(b); });

      THEN("equal keys keep their relative tag order")
      {
        REQUIRE(keys == std::vector<int>{1, 1, 2, 2});
        REQUIRE(tags == std::vector<char>{'b', 'd', 'a', 'c'});
      }
    }
  }

  GIVEN("two zipped vectors and two iterators")
  {
    std::vector<int> first  = {1, 2, 3};
    std::vector<int> second = {10, 20, 30};
    auto             zipped = gst::ranges::views::zip(first, second);

    WHEN("std::iter_swap is called")
    {
      std::iter_swap(zipped.begin(), zipped.begin() + 1);

      THEN("both components are swapped")
      {
        REQUIRE(first == std::vector<int>{2, 1, 3});
        REQUIRE(second == std::vector<int>{20, 10, 30});
      }
    }

    WHEN("std::swap is called on proxy references")
    {
      using std::swap;
      swap(*zipped.begin(), *(zipped.begin() + 1));

      THEN("both components are swapped")
      {
        REQUIRE(first == std::vector<int>{2, 1, 3});
        REQUIRE(second == std::vector<int>{20, 10, 30});
      }
    }
  }

  GIVEN("a zipped vector<bool> and vector<int>")
  {
    std::vector<bool> flags  = {false, false, false};
    std::vector<int>  values = {1, 2, 3};
    auto              zipped = gst::ranges::views::zip(flags, values);

    WHEN("assigning through the proxy reference")
    {
      auto it          = zipped.begin();
      std::get<0>(*it) = true;
      std::get<1>(*it) = 11;
      ++it;
      std::get<0>(*it) = true;

      THEN("the underlying vector<bool> bits change")
      {
        REQUIRE(flags[0]);
        REQUIRE(flags[1]);
        REQUIRE_FALSE(flags[2]);
        REQUIRE(values[0] == 11);
      }
    }

    WHEN("a whole value tuple is assigned through the proxy")
    {
      auto it = zipped.begin();
      *it     = std::make_tuple(true, 11);

      THEN("the underlying vector<bool> bit and int change")
      {
        REQUIRE(flags[0]);
        REQUIRE_FALSE(flags[1]);
        REQUIRE_FALSE(flags[2]);
        REQUIRE(values[0] == 11);
      }
    }
  }

  GIVEN("a zipped vector<bool> and vector<int> with distinct elements")
  {
    std::vector<bool> flags  = {false, true, false};
    std::vector<int>  values = {3, 1, 2};
    auto              zipped = gst::ranges::views::zip(flags, values);

    WHEN("std::sort is called")
    {
      std::sort(zipped.begin(),
                zipped.end(),
                [](auto a, auto b) { return std::get<1>(a) < std::get<1>(b); });

      THEN("both components are reordered together")
      {
        REQUIRE(flags[0]);
        REQUIRE_FALSE(flags[1]);
        REQUIRE_FALSE(flags[2]);
        REQUIRE(values == std::vector<int>{1, 2, 3});
      }
    }

    WHEN("std::swap is called on proxy references")
    {
      using std::swap;
      swap(*zipped.begin(), *(zipped.begin() + 1));

      THEN("both components are swapped")
      {
        REQUIRE(flags[0]);
        REQUIRE_FALSE(flags[1]);
        REQUIRE_FALSE(flags[2]);
        REQUIRE(values == std::vector<int>{1, 3, 2});
      }
    }
  }

  GIVEN("a zipped pair of vectors accessed through structured bindings")
  {
    std::vector<int> first  = {1, 2, 3};
    std::vector<int> second = {10, 20, 30};
    auto             zipped = gst::ranges::views::zip(first, second);
    auto             it     = zipped.begin();

    WHEN("the proxy is decomposed by value")
    {
      auto [a, b] = *it;
      a           = 4;
      b           = 40;

      THEN("the assignments write through to the containers")
      {
        REQUIRE(first[0] == 4);
        REQUIRE(second[0] == 40);
      }
    }

    WHEN("the proxy is decomposed through a forwarding reference")
    {
      auto&& [a, b] = *it;
      a             = 5;
      b             = 50;

      THEN("the assignments write through to the containers")
      {
        REQUIRE(first[0] == 5);
        REQUIRE(second[0] == 50);
      }
    }

    WHEN("the proxy is decomposed through a named lvalue")
    {
      auto proxy   = *it;
      auto& [a, b] = proxy;
      a            = 6;
      b            = 60;

      THEN("the assignments write through to the containers")
      {
        REQUIRE(first[0] == 6);
        REQUIRE(second[0] == 60);
      }
    }
  }

// C++23-only: the header enables the basic_common_reference specializations
// (and therefore these concept checks) only there.
#if __cplusplus > 202002L || (defined(_MSVC_LANG) && _MSVC_LANG > 202002L)
  GIVEN("a zip_view over mutable vectors")
  {
    std::vector<int> first  = {1, 2, 3};
    std::vector<int> second = {4, 5, 6};
    auto             zipped = gst::ranges::views::zip(first, second);

    THEN("the mutable iterator is writable and sortable")
    {
      using iterator = decltype(zipped)::iterator;
      STATIC_REQUIRE(std::indirectly_writable<iterator, std::tuple<int, int>>);
      STATIC_REQUIRE(std::sortable<iterator>);
    }
  }

  GIVEN("a zip_view over const vectors")
  {
    std::vector<int> const first  = {1, 2, 3};
    std::vector<int> const second = {4, 5, 6};
    auto                   zipped = gst::ranges::views::zip(first, second);

    THEN("the const iterator is not writable or sortable")
    {
      using const_iterator = decltype(zipped)::const_iterator<>;
      STATIC_REQUIRE(!std::indirectly_writable<const_iterator, std::tuple<int, int>>);
      STATIC_REQUIRE(!std::sortable<const_iterator>);
    }
  }

  GIVEN("an owning zip_view over mutable rvalue vectors")
  {
    auto zipped = gst::ranges::views::zip(std::vector<int>{1, 2, 3}, std::vector<int>{4, 5, 6});

    THEN("the const iterator is not writable or sortable")
    {
      using const_iterator = decltype(zipped)::const_iterator<>;
      STATIC_REQUIRE(!std::indirectly_writable<const_iterator, std::tuple<int, int>>);
      STATIC_REQUIRE(!std::sortable<const_iterator>);
    }
  }
#endif
}
