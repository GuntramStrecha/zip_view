#include "zip_view.hpp"

#ifdef __clang__
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wunsafe-buffer-usage"
#include <catch2/catch_test_macros.hpp>
#pragma clang diagnostic pop
#else
#include <catch2/catch_test_macros.hpp>
#endif

#include <tuple>
#include <vector>

namespace
{
struct mutable_only_range
{
  std::vector<int> data = {1, 2, 3};

  auto begin() -> decltype(data.begin()) { return data.begin(); }
  auto end() -> decltype(data.end()) { return data.end(); }
};
} // namespace

SCENARIO("zip_view over a mutable-only range supports non-const iteration", "[const]")
{
  GIVEN("a mutable-only range lvalue")
  {
    mutable_only_range range;

    WHEN("it is zipped and iterated")
    {
      auto zipped = gst::ranges::views::zip(range);

      THEN("the iteration compiles and visits every element")
      {
        int sum = 0;
        for (auto&& element : zipped) { sum += std::get<0>(element); }
        REQUIRE(sum == 6);
      }

      THEN("const iteration stays available through shallow ref_view constness")
      {
        STATIC_REQUIRE(gst::detail::has_const_begin_end<decltype(zipped)>::value);
      }
    }
  }

  GIVEN("a mutable-only range rvalue owned by zip_view")
  {
    WHEN("it is zipped and iterated")
    {
      auto zipped = gst::ranges::views::zip(mutable_only_range{});

      THEN("the iteration compiles and visits every element")
      {
        int sum = 0;
        for (auto&& element : zipped) { sum += std::get<0>(element); }
        REQUIRE(sum == 6);
      }

      THEN("const iteration is not instantiated")
      {
        STATIC_REQUIRE(!gst::detail::has_const_begin_end<decltype(zipped)>::value);
      }
    }
  }

  GIVEN("a mutable-only range zipped with a standard container")
  {
    mutable_only_range range;
    std::vector<int>   other = {10, 20, 30};

    WHEN("the zip is iterated")
    {
      auto zipped = gst::ranges::views::zip(range, other);

      THEN("iteration stops at the shortest range and updates values")
      {
        int sum = 0;
        for (auto&& element : zipped)
        {
          std::get<0>(element) += std::get<1>(element);
          sum                  += std::get<0>(element);
        }
        REQUIRE(sum == 66);
        REQUIRE(range.data[0] == 11);
        REQUIRE(range.data[1] == 22);
        REQUIRE(range.data[2] == 33);
      }
    }
  }
}
