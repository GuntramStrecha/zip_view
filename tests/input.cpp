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
#include <tuple>
#include <type_traits>
#include <utility>
#include <vector>

namespace
{
template <typename T, typename = void>
struct has_subscript : std::false_type
{};

template <typename T>
struct has_subscript<T, std::void_t<decltype(std::declval<T&>()[0])>> : std::true_type
{};

template <typename T, typename = void>
struct has_decrement : std::false_type
{};

template <typename T>
struct has_decrement<T, std::void_t<decltype(--std::declval<T&>())>> : std::true_type
{};

template <typename T, typename = void>
struct has_less : std::false_type
{};

template <typename T>
struct has_less<T, std::void_t<decltype(std::declval<T const&>() < std::declval<T const&>())>>
  : std::true_type
{};

class single_pass_range
{
public:
  class iterator
  {
  public:
    using iterator_category = std::input_iterator_tag;
    using value_type        = int;
    using difference_type   = std::ptrdiff_t;
    using pointer           = int const*;
    using reference         = int const&;

    [[maybe_unused]] iterator() = default;
    iterator(std::vector<int> const* values, std::size_t index, int* increments = nullptr)
      : values_(values), index_(index), increments_(increments)
    {}

    auto operator*() const -> int const& { return (*values_)[index_]; }
    auto operator++() -> iterator&
    {
      ++index_;
      if (increments_ != nullptr) { ++*increments_; }
      return *this;
    }
    [[maybe_unused]] auto operator++(int) -> iterator
    {
      iterator tmp = *this;
      ++(*this);
      return tmp;
    }
    auto operator==(iterator const& other) const -> bool
    {
      return values_ == other.values_ && index_ == other.index_;
    }
    [[maybe_unused]] auto operator!=(iterator const& other) const -> bool
    {
      return !(*this == other);
    }

  private:
    std::vector<int> const* values_     = nullptr;
    std::size_t             index_      = 0;
    int*                    increments_ = nullptr;
  };

  explicit single_pass_range(std::vector<int> values, int* increments = nullptr)
    : values_(std::move(values)), increments_(increments)
  {}

  auto begin() -> iterator { return iterator(&values_, 0, increments_); }
  auto end() -> iterator { return iterator(&values_, values_.size(), increments_); }

private:
  std::vector<int> values_;
  int*             increments_ = nullptr;
};
} // namespace

SCENARIO("zip_view supports input-only ranges", "[input]")
{
  GIVEN("a single-pass range zipped with a vector")
  {
    int               increments = 0;
    single_pass_range range({1, 2, 3}, &increments);
    std::vector<int>  other = {10, 20, 30};

    WHEN("the zip is iterated with a range-based for loop")
    {
      auto zipped = gst::ranges::views::zip(range, other);

      std::vector<int> visited;
      for (auto&& element : zipped)
      {
        visited.push_back(std::get<0>(element));
        REQUIRE(std::get<1>(element) == std::get<0>(element) * 10);
      }

      THEN("every element is visited exactly once")
      {
        REQUIRE(visited == std::vector<int>{1, 2, 3});
        REQUIRE(increments == 3);
      }

      THEN("the weakest iterator category is input_iterator_tag")
      {
        using iterator_type = decltype(zipped.begin());
        using category      = typename std::iterator_traits<iterator_type>::iterator_category;
        STATIC_REQUIRE(std::is_same<category, std::input_iterator_tag>::value);
      }

      THEN("multipass-only operations are disabled")
      {
        using iterator_type = decltype(zipped.begin());
        STATIC_REQUIRE(!has_subscript<iterator_type>::value);
        STATIC_REQUIRE(!has_decrement<iterator_type>::value);
        STATIC_REQUIRE(!has_less<iterator_type>::value);
      }
    }

    WHEN("front() is called before any iteration")
    {
      auto zipped = gst::ranges::views::zip(range, other);

      THEN("front() is available on non-empty input-only zips")
      {
        REQUIRE(std::get<0>(zipped.front()) == 1);
        REQUIRE(std::get<1>(zipped.front()) == 10);
      }
    }
  }

  GIVEN("an owning input-only range zipped with an owning vector")
  {
    auto zipped = gst::ranges::views::zip(single_pass_range(std::vector<int>{4, 5, 6}),
                                          std::vector<int>{7, 8, 9});

    WHEN("the zip is iterated")
    {
      std::vector<int> visited;
      for (auto&& element : zipped)
      {
        visited.push_back(std::get<0>(element));
        REQUIRE(std::get<1>(element) == std::get<0>(element) + 3);
      }

      THEN("the input elements are visited exactly once")
      {
        REQUIRE(visited == std::vector<int>{4, 5, 6});
      }
    }

    WHEN("front() is called before any iteration")
    {
      THEN("front() is available on owning input-only zips")
      {
        REQUIRE(std::get<0>(zipped.front()) == 4);
        REQUIRE(std::get<1>(zipped.front()) == 7);
      }
    }
  }
}
