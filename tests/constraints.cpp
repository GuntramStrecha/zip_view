#include "zip_view.hpp"

#ifdef __clang__
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wunsafe-buffer-usage"
#include <catch2/catch_test_macros.hpp>
#pragma clang diagnostic pop
#else
#include <catch2/catch_test_macros.hpp>
#endif

#include <type_traits>
#include <utility>
#include <vector>

namespace
{
template <typename T, typename = void>
struct can_zip : std::false_type
{};

template <typename T>
struct can_zip<T, std::void_t<decltype(gst::ranges::views::zip(std::declval<T>()))>>
  : std::true_type
{};
} // namespace

SCENARIO("views::zip accepts only range-like arguments", "[constraints]")
{
  GIVEN("a detection trait for whether views::zip is callable")
  {
    THEN("an lvalue range is accepted")
    { STATIC_REQUIRE(can_zip<std::vector<int>&>::value); }

    THEN("a non-range is rejected") { STATIC_REQUIRE(!can_zip<int>::value); }

    THEN("an rvalue range is accepted")
    { STATIC_REQUIRE(can_zip<std::vector<int>>::value); }
  }
}
