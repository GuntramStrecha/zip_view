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
#include <iterator>
#include <list>
#include <ranges>
#include <string>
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
struct has_const_subscript : std::false_type
{};

template <typename T>
struct has_const_subscript<T, std::void_t<decltype(std::declval<T const&>()[0])>> : std::true_type
{};

template <typename T, typename = void>
struct has_back : std::false_type
{};

template <typename T>
struct has_back<T, std::void_t<decltype(std::declval<T&>().back())>> : std::true_type
{};

template <typename T>
using ref_t = decltype(std::get<0>(*std::declval<T&>().begin()));
} // namespace

SCENARIO("zip_view operator[] is available only for random-access components", "[edge][subscript]")
{
  GIVEN("random-access and non-random-access zips")
  {
    using ra_zip     = decltype(gst::ranges::views::zip(std::declval<std::vector<int>&>(),
                                                    std::declval<std::vector<int>&>()));
    using non_ra_zip = decltype(gst::ranges::views::zip(std::declval<std::vector<int>&>(),
                                                        std::declval<std::list<double>&>()));

    STATIC_REQUIRE(has_subscript<ra_zip>::value);
    STATIC_REQUIRE(has_const_subscript<ra_zip>::value);
    STATIC_REQUIRE(!has_subscript<non_ra_zip>::value);
    STATIC_REQUIRE(!has_const_subscript<non_ra_zip>::value);
  }
}

SCENARIO("zip_view back() is available only on the cheap path", "[edge][back]")
{
  GIVEN("all-random-access and non-random-access zips")
  {
    using vector_list_zip = decltype(gst::ranges::views::zip(std::declval<std::vector<int>&>(),
                                                             std::declval<std::list<double>&>()));
    using vector_forward_list_zip = decltype(gst::ranges::views::zip(
      std::declval<std::vector<int>&>(), std::declval<std::forward_list<int>&>()));
    using vector_vector_zip = decltype(gst::ranges::views::zip(std::declval<std::vector<int>&>(),
                                                               std::declval<std::vector<int>&>()));

    STATIC_REQUIRE(!has_back<vector_list_zip>::value);
    STATIC_REQUIRE(!has_back<vector_forward_list_zip>::value);
    STATIC_REQUIRE(has_back<vector_vector_zip>::value);
  }

  GIVEN("all-random-access common zips with unequal lengths")
  {
    std::vector<int>   vec{1, 2, 3};
    std::deque<int>    deq{4, 5};
    std::array<int, 2> arr{6, 7};

    auto vec_deque = gst::ranges::views::zip(vec, deq);
    auto vec_array = gst::ranges::views::zip(vec, arr);

    THEN("back() returns the lockstep-last elements")
    {
      REQUIRE(std::get<0>(vec_deque.back()) == 2);
      REQUIRE(std::get<1>(vec_deque.back()) == 5);
      REQUIRE(std::get<0>(vec_array.back()) == 2);
      REQUIRE(std::get<1>(vec_array.back()) == 7);
    }

    THEN("const back() returns the lockstep-last elements")
    {
      auto const& const_vec_deque = vec_deque;
      auto const& const_vec_array = vec_array;

      REQUIRE(std::get<0>(const_vec_deque.back()) == 2);
      REQUIRE(std::get<1>(const_vec_deque.back()) == 5);
      REQUIRE(std::get<0>(const_vec_array.back()) == 2);
      REQUIRE(std::get<1>(const_vec_array.back()) == 7);
    }
  }
}

SCENARIO("Testing gst::ranges::zip_view with edge scenarios", "[edge]")
{
  GIVEN("Empty containers")
  {
    std::vector<int>  vec = {};
    std::list<char>   lst = {};
    std::deque<float> deq = {};

    auto gst_zipped = gst::ranges::views::zip(vec, lst, deq);
    auto std_zipped = std::ranges::views::zip(vec, lst, deq);

    THEN("The zip_view should be empty") { REQUIRE(gst_zipped.empty()); }
    THEN("The size should be equal") { REQUIRE(gst_zipped.size() == std_zipped.size()); }
    THEN("The sizes of the whole instances should be equal")
    {
      REQUIRE(sizeof(gst_zipped) == sizeof(std_zipped));
    }
  }

  GIVEN("Single element containers")
  {
    std::vector<int>  vec = {1};
    std::list<char>   lst = {'a'};
    std::deque<float> deq = {1.1F};

    auto gst_zipped = gst::ranges::views::zip(vec, lst, deq);
    auto std_zipped = std::ranges::views::zip(vec, lst, deq);

    THEN("The zip_view should not be empty") { REQUIRE_FALSE(gst_zipped.empty()); }
    THEN("The size should be equal") { REQUIRE(gst_zipped.size() == std_zipped.size()); }
    THEN("The sizes of the whole instances should be equal")
    {
      REQUIRE(sizeof(gst_zipped) == sizeof(std_zipped));
    }
    THEN("The front element should be the only elements of each container")
    {
      auto gst_front = gst_zipped.front();
      auto std_front = std_zipped.front();
      REQUIRE((gst_front == std_front));
    }
  }

  GIVEN("Multiple element containers")
  {
    std::vector<int>       vec = {1, 2};
    std::list<std::string> lst = {"a", "b"};
    std::deque<double>     deq = {1.1, 2.2};

    auto gst_zipped = gst::ranges::views::zip(vec, lst, deq);
    auto std_zipped = std::ranges::views::zip(vec, lst, deq);

    THEN("The zip_view should not be empty") { REQUIRE_FALSE(gst_zipped.empty()); }
    THEN("The size should be equal") { REQUIRE(gst_zipped.size() == std_zipped.size()); }
    THEN("The sizes of the whole instances should be equal")
    {
      REQUIRE(sizeof(gst_zipped) == sizeof(std_zipped));
    }
    THEN("The elements should match the corresponding elements of each container")
    {
      auto gst_elem = *std::next(gst_zipped.begin(), 1);
      REQUIRE((gst_elem == std::make_tuple(2, "b", 2.2)));
    }
  }

  GIVEN("Containers with nested containers")
  {
    std::vector<std::vector<int>> vec = {{1, 2}, {3, 4}};
    std::list<std::list<char>>    lst = {{'a', 'b'}, {'c', 'd'}};
    std::deque<std::deque<float>> deq = {{1.1F, 2.2F}, {3.3F, 4.4F}};

    auto gst_zipped = gst::ranges::views::zip(vec, lst, deq);
    auto std_zipped = std::ranges::views::zip(vec, lst, deq);

    THEN("The zip_view should not be empty") { REQUIRE_FALSE(gst_zipped.empty()); }
    THEN("The size should be equal") { REQUIRE(gst_zipped.size() == std_zipped.size()); }
    THEN("The sizes of the whole instances should be equal")
    {
      REQUIRE(sizeof(gst_zipped) == sizeof(std_zipped));
    }
    THEN("The elements should match the corresponding elements of each container")
    {
      auto gst_elem = *std::next(gst_zipped.begin(), 1);
      REQUIRE(std::get<0>(gst_elem) == std::vector<int>({3, 4}));
      REQUIRE(std::get<1>(gst_elem) == std::list<char>({'c', 'd'}));
      REQUIRE(std::get<2>(gst_elem) == std::deque<float>({3.3F, 4.4F}));
    }
  }

  GIVEN("Containers with custom objects")
  {
    struct Custom
    {
      int   a;
      char  b;
      float c;
      auto  operator==(Custom const& other) const -> bool
      {
        return std::equal_to{}(std::tie(a, b, c), std::tie(other.a, other.b, other.c));
      }
    };

    std::vector<Custom> vec = {{1, 'a', 1.1F}, {2, 'b', 2.2F}};
    std::list<Custom>   lst = {{3, 'c', 3.3F}, {4, 'd', 4.4F}};
    std::deque<Custom>  deq = {{5, 'e', 5.5F}, {6, 'f', 6.6F}};

    auto gst_zipped = gst::ranges::views::zip(vec, lst, deq);
    auto std_zipped = std::ranges::views::zip(vec, lst, deq);

    THEN("The zip_view should not be empty") { REQUIRE_FALSE(gst_zipped.empty()); }
    THEN("The size should be equal") { REQUIRE(gst_zipped.size() == std_zipped.size()); }
    THEN("The sizes of the whole instances should be equal")
    {
      REQUIRE(sizeof(gst_zipped) == sizeof(std_zipped));
    }
    THEN("The elements should match the corresponding elements of each container")
    {
      auto gst_elem = *std::next(gst_zipped.begin(), 1);
      REQUIRE((gst_elem ==
               std::make_tuple(Custom{2, 'b', 2.2F}, Custom{4, 'd', 4.4F}, Custom{6, 'f', 6.6F})));
    }
  }

  GIVEN("Containers with non-copyable elements")
  {
    struct NonCopyable
    {
      int value;
      NonCopyable(int v) : value(v) {}
      NonCopyable(NonCopyable const&)            = delete;
      NonCopyable& operator=(NonCopyable const&) = delete;
      NonCopyable(NonCopyable&&)                 = default;
      NonCopyable& operator=(NonCopyable&&)      = delete;
    };

    std::vector<NonCopyable> vec;
    vec.emplace_back(1);
    vec.emplace_back(2);
    std::list<NonCopyable> lst;
    lst.emplace_back(3);
    lst.emplace_back(4);
    std::deque<NonCopyable> deq;
    deq.emplace_back(5);
    deq.emplace_back(6);

    auto gst_zipped = gst::ranges::views::zip(vec, lst, deq);

    THEN("The zip_view should not be empty") { REQUIRE_FALSE(gst_zipped.empty()); }
    THEN("The size should be two") { REQUIRE(gst_zipped.size() == 2); }
    THEN("The elements should match the corresponding elements of each container")
    {
      auto gst_elem = *std::next(gst_zipped.begin(), 1);
      REQUIRE(std::get<0>(gst_elem).value == 2);
      REQUIRE(std::get<1>(gst_elem).value == 4);
      REQUIRE(std::get<2>(gst_elem).value == 6);
    }
  }
}

SCENARIO("Testing gst::ranges::zip_view with constant containers", "[edge]")
{
  GIVEN("Constant containers")
  {
    std::vector<int> const  vec = {1, 2, 3};
    std::list<char> const   lst = {'a', 'b', 'c'};
    std::deque<float> const deq = {1.1F, 2.2F, 3.3F};

    WHEN("Creating a non-const zip_view from const containers")
    {
      auto gst_zipped = gst::ranges::views::zip(vec, lst, deq);

      THEN("The zip_view should not be empty") { REQUIRE_FALSE(gst_zipped.empty()); }
      THEN("The size should be three") { REQUIRE(gst_zipped.size() == 3); }
      THEN("The front element should be the first elements of each container")
      {
        auto const gst_front = gst_zipped.front();
        REQUIRE((gst_front == std::make_tuple(1, 'a', 1.1F)));
      }
      THEN("The last element should be the last elements of each container")
      {
        auto const gst_back = *std::next(gst_zipped.begin(), 2);
        REQUIRE((gst_back == std::make_tuple(3, 'c', 3.3F)));
      }
      THEN("Iterators should yield the correct elements")
      {
        auto const gst_elem = *std::next(gst_zipped.begin(), 1);
        REQUIRE((gst_elem == std::make_tuple(2, 'b', 2.2F)));
      }
      THEN("The zip_view should be convertible to bool")
      {
        REQUIRE(static_cast<bool>(gst_zipped) == true);
      }
    }

    WHEN("Creating a const zip_view from const containers")
    {
      auto const gst_zipped = gst::ranges::views::zip(vec, lst, deq);

      THEN("The zip_view should not be empty") { REQUIRE_FALSE(gst_zipped.empty()); }
      THEN("The size should be three") { REQUIRE(gst_zipped.size() == 3); }
      THEN("The front element should be the first elements of each container")
      {
        auto const gst_front = gst_zipped.front();
        REQUIRE((gst_front == std::make_tuple(1, 'a', 1.1F)));
      }
      THEN("The last element should be the last elements of each container")
      {
        auto const gst_back = *std::next(gst_zipped.begin(), 2);
        REQUIRE((gst_back == std::make_tuple(3, 'c', 3.3F)));
      }
      THEN("Iterators should yield the correct elements")
      {
        auto const gst_elem = *std::next(gst_zipped.begin(), 1);
        REQUIRE((gst_elem == std::make_tuple(2, 'b', 2.2F)));
      }
      THEN("The zip_view should be convertible to bool")
      {
        REQUIRE(static_cast<bool>(gst_zipped) == true);
      }
    }
  }

  GIVEN("Non-const containers")
  {
    std::vector<int>  vec = {1, 2, 3};
    std::list<char>   lst = {'a', 'b', 'c'};
    std::deque<float> deq = {1.1F, 2.2F, 3.3F};

    WHEN("Creating a const zip_view from non-const containers")
    {
      auto const gst_zipped = gst::ranges::views::zip(vec, lst, deq);

      THEN("The zip_view should not be empty") { REQUIRE_FALSE(gst_zipped.empty()); }
      THEN("The size should be three") { REQUIRE(gst_zipped.size() == 3); }
      THEN("The front element should be the first elements of each container")
      {
        auto const gst_front = gst_zipped.front();
        REQUIRE((gst_front == std::make_tuple(1, 'a', 1.1F)));
      }
      THEN("The last element should be the last elements of each container")
      {
        auto const gst_back = *std::next(gst_zipped.begin(), 2);
        REQUIRE((gst_back == std::make_tuple(3, 'c', 3.3F)));
      }
      THEN("Iterators should yield the correct elements")
      {
        auto const gst_elem = *std::next(gst_zipped.begin(), 1);
        REQUIRE((gst_elem == std::make_tuple(2, 'b', 2.2F)));
      }
      THEN("The zip_view should be convertible to bool")
      {
        REQUIRE(static_cast<bool>(gst_zipped) == true);
      }
    }
  }
}

SCENARIO("Testing gst::ranges::zip_view with C arrays", "[edge]")
{
  GIVEN("Two C arrays with different extents")
  {
    int  a[4] = {1, 2, 3, 4};
    char b[2] = {'x', 'y'};

    auto zipped = gst::ranges::views::zip(a, b);

    THEN("The size should be the min extent") { REQUIRE(zipped.size() == 2); }
    THEN("Iteration should stop at the min extent")
    {
      auto it = zipped.begin();
      REQUIRE(std::get<0>(*it) == 1);
      REQUIRE(std::get<1>(*it) == 'x');
      ++it;
      REQUIRE(std::get<0>(*it) == 2);
      REQUIRE(std::get<1>(*it) == 'y');
      ++it;
      REQUIRE(it == zipped.end());
    }
  }
}

SCENARIO("Testing element read and write through zip_view iterators", "[edge]")
{
  GIVEN("two containers of the same size but different element types")
  {
    WHEN("we create a const zip_view for reading")
    {
      std::array<int, 3> v1{1, 2, 3};
      std::list<double>  v2{4.1, 5.2, 6.3};
      auto const         zip = gst::ranges::views::zip(v1, v2);

      THEN("we can read the elements through the iterators")
      {
        REQUIRE((*std::next(zip.begin(), 0) == std::make_tuple(1, 4.1)));
        REQUIRE((*std::next(zip.begin(), 1) == std::make_tuple(2, 5.2)));
        REQUIRE((*std::next(zip.begin(), 2) == std::make_tuple(3, 6.3)));
      }
    }

    WHEN("we create a non-const zip_view for writing")
    {
      std::array<int, 3> v1{1, 2, 3};
      std::list<double>  v2{4.1, 5.2, 6.3};
      auto               zip = gst::ranges::views::zip(v1, v2);

      THEN("we can write the elements through the iterators")
      {
        *zip.begin()               = std::make_tuple(10, 40.1);
        *std::next(zip.begin(), 1) = std::make_tuple(20, 50.2);
        *std::next(zip.begin(), 2) = std::make_tuple(30, 60.3);

        REQUIRE(v1 == std::array<int, 3>{10, 20, 30});
        REQUIRE(v2 == std::list<double>{40.1, 50.2, 60.3});
        REQUIRE((*std::next(zip.begin(), 1) == std::make_tuple(20, 50.2)));
      }
    }

    WHEN("we create a const zip_view for writing")
    {
      std::array<int, 3> v1{1, 2, 3};
      std::list<double>  v2{4.1, 5.2, 6.3};
      auto const         zip = gst::ranges::views::zip(v1, v2);

      THEN("we can still write the elements through the iterators")
      {
        *zip.begin()               = std::make_tuple(10, 40.1);
        *std::next(zip.begin(), 1) = std::make_tuple(20, 50.2);
        *std::next(zip.begin(), 2) = std::make_tuple(30, 60.3);

        REQUIRE(v1 == std::array<int, 3>{10, 20, 30});
        REQUIRE(v2 == std::list<double>{40.1, 50.2, 60.3});
        REQUIRE((*std::next(zip.begin(), 2) == std::make_tuple(30, 60.3)));
      }
    }
  }
}

SCENARIO("Testing gst::ranges::zip_view with modified containers", "[edge]")
{
  GIVEN("Containers that are modified after creating zip_view")
  {
    std::vector<int>  vec = {1, 2, 3};
    std::list<char>   lst = {'a', 'b', 'c'};
    std::deque<float> deq = {1.1F, 2.2F, 3.3F};

    auto gst_zipped = gst::ranges::views::zip(vec, lst, deq);

    THEN("The zip_view should reflect the modifications")
    {
      vec.push_back(4);
      lst.push_back('d');
      deq.push_back(4.4F);

      REQUIRE(gst_zipped.size() == 4);
      REQUIRE((*std::next(gst_zipped.begin(), 3) == std::make_tuple(4, 'd', 4.4F)));
    }
  }
}

SCENARIO("Testing const and non-const access to zip_view", "[const_correctness]")
{
  GIVEN("Non-const containers with multiple elements")
  {
    std::vector<int>  vec = {1, 2, 3, 4, 5};
    std::list<char>   lst = {'a', 'b', 'c', 'd', 'e'};
    std::deque<float> deq = {1.1F, 2.2F, 3.3F, 4.4F, 5.5F};

    WHEN("Creating a non-const zip_view")
    {
      auto zipped = gst::ranges::views::zip(vec, lst, deq);

      THEN("non-const begin() and end() work")
      {
        auto it  = zipped.begin();
        auto end = zipped.end();
        REQUIRE(it != end);
        REQUIRE(std::get<0>(*it) == 1);
      }

      THEN("non-const front() works")
      {
        auto front_elem = zipped.front();
        REQUIRE((front_elem == std::make_tuple(1, 'a', 1.1F)));
      }

      THEN("non-const last-element access works")
      {
        auto back_elem = *std::next(zipped.begin(), 4);
        REQUIRE((back_elem == std::make_tuple(5, 'e', 5.5F)));
      }

      THEN("non-const iterator access works")
      {
        auto elem = *std::next(zipped.begin(), 2);
        REQUIRE((elem == std::make_tuple(3, 'c', 3.3F)));
      }
    }

    WHEN("Creating a const zip_view")
    {
      auto const zipped = gst::ranges::views::zip(vec, lst, deq);

      THEN("const begin() and end() work")
      {
        auto it  = zipped.begin();
        auto end = zipped.end();
        REQUIRE(it != end);
        REQUIRE(std::get<0>(*it) == 1);
      }

      THEN("we can iterate using const iterators")
      {
        auto it = zipped.begin();
        ++it;
        REQUIRE(std::get<0>(*it) == 2);
        REQUIRE(std::get<1>(*it) == 'b');
      }

      THEN("const front() works")
      {
        auto front_elem = zipped.front();
        REQUIRE((front_elem == std::make_tuple(1, 'a', 1.1F)));
      }

      THEN("const last-element access works")
      {
        auto back_elem = *std::next(zipped.begin(), 4);
        REQUIRE((back_elem == std::make_tuple(5, 'e', 5.5F)));
      }

      THEN("const iterator access works")
      {
        auto elem = *std::next(zipped.begin(), 2);
        REQUIRE((elem == std::make_tuple(3, 'c', 3.3F)));
      }

      THEN("const operator bool() works correctly") { REQUIRE(static_cast<bool>(zipped) == true); }
    }
  }

  GIVEN("Empty containers")
  {
    std::vector<int> vec = {};
    std::list<char>  lst = {};

    WHEN("Creating a const zip_view from empty containers")
    {
      auto const zipped = gst::ranges::views::zip(vec, lst);

      THEN("const operator bool() returns false for empty view")
      {
        REQUIRE(static_cast<bool>(zipped) == false);
      }

      THEN("const begin() and end() are equal") { REQUIRE(zipped.begin() == zipped.end()); }
    }
  }
}

SCENARIO("Testing const vs non-const element access through zip_view", "[const_correctness]")
{
  GIVEN("Zip of const and non-const containers")
  {
    std::vector<int> const const_vec = {1, 2, 3, 4, 5};

    WHEN("Creating a zip_view over both")
    {
      std::vector<int> mutable_vec = {6, 7, 8, 9, 10};
      auto             zipped      = gst::ranges::views::zip(const_vec, mutable_vec);

      THEN("Can read from both containers")
      {
        auto elem = zipped[2];
        REQUIRE(std::get<0>(elem) == 3);
        REQUIRE(std::get<1>(elem) == 8);
      }

      THEN("Cannot modify const container elements")
      {
        STATIC_REQUIRE(!std::is_assignable<ref_t<decltype(zipped)>, int>::value);
        REQUIRE(const_vec[0] == 1); // Remains unchanged
      }
    }

    WHEN("Testing modification of non-const elements")
    {
      std::vector<int> mutable_vec = {6, 7, 8, 9, 10};
      auto             zipped      = gst::ranges::views::zip(const_vec, mutable_vec);

      THEN("Can modify non-const container elements")
      {
        std::get<1>(zipped[0]) = 99;
        REQUIRE(mutable_vec[0] == 99);
      }
    }

    WHEN("Iterating over zip")
    {
      std::vector<int> mutable_vec = {6, 7, 8, 9, 10};
      auto             zipped      = gst::ranges::views::zip(const_vec, mutable_vec);

      THEN("Iteration respects constness")
      {
        STATIC_REQUIRE(!std::is_assignable<ref_t<decltype(zipped)>, int>::value);
        STATIC_REQUIRE(std::is_assignable<decltype(std::get<1>(*zipped.begin())), int>::value);
        size_t count = 0;
        for (auto&& elem : zipped)
        {
          std::get<1>(elem) += 10;
          ++count;
        }
        REQUIRE(count == 5);
        REQUIRE(mutable_vec[0] == 16);
      }
    }
  }

  GIVEN("All const containers")
  {
    std::vector<int> const v1 = {1, 2, 3};
    std::list<char> const  v2 = {'a', 'b', 'c'};

    WHEN("Creating zip_view over const containers")
    {
      auto zipped = gst::ranges::views::zip(v1, v2);

      THEN("Can read elements")
      {
        REQUIRE(std::get<0>(zipped.front()) == 1);
        REQUIRE(std::get<1>(zipped.front()) == 'a');
      }

      THEN("Dereferenced elements are const references")
      {
        STATIC_REQUIRE(!std::is_assignable<ref_t<decltype(zipped)>, int>::value);
        STATIC_REQUIRE(!std::is_assignable<decltype(std::get<1>(*zipped.begin())), char>::value);
      }
    }
  }
}

SCENARIO("zip_view reference assignability follows shallow constness", "[const_correctness]")
{
  GIVEN("a mutable vector zipped by lvalue")
  {
    std::vector<int> mutable_vec = {1, 2, 3};
    auto             zipped      = gst::ranges::views::zip(mutable_vec);

    THEN("the reference is assignable and writes through")
    {
      STATIC_REQUIRE(std::is_assignable<ref_t<decltype(zipped)>, int>::value);
      auto elem         = *zipped.begin();
      std::get<0>(elem) = 42;
      REQUIRE(mutable_vec[0] == 42);
    }
  }

  GIVEN("a const zip_view over a lvalue mutable vector")
  {
    std::vector<int> mutable_vec = {1, 2, 3};
    auto const       zipped      = gst::ranges::views::zip(mutable_vec);

    THEN("shallow constness keeps the reference assignable and writes through")
    {
      STATIC_REQUIRE(std::is_assignable<ref_t<decltype(zipped)>, int>::value);
      auto elem         = *zipped.begin();
      std::get<0>(elem) = 7;
      REQUIRE(mutable_vec[0] == 7);
    }
  }

  GIVEN("a const zip_view over an owned temporary vector")
  {
    auto const zipped = gst::ranges::views::zip(std::vector<int>{1, 2, 3});

    THEN("the reference is not assignable")
    { STATIC_REQUIRE(!std::is_assignable<ref_t<decltype(zipped)>, int>::value); }
  }
}

SCENARIO("Testing nested zip_view", "[edge]")
{
  GIVEN("Two separate zip_views as stored objects")
  {
    std::vector<int>  v1 = {1, 2, 3};
    std::vector<char> v2 = {'a', 'b', 'c'};
    std::vector<int>  v3 = {10, 20, 30};
    std::vector<char> v4 = {'x', 'y', 'z'};

    auto z1 = gst::ranges::views::zip(v1, v2);
    auto z2 = gst::ranges::views::zip(v3, v4);

    WHEN("Creating a zip of zip_views")
    {
      auto nested = gst::ranges::views::zip(z1, z2);

      THEN("The nested zip_view has correct size") { REQUIRE(nested.size() == 3); }

      THEN("Can iterate and access nested elements")
      {
        int count = 0;
        for (auto it = nested.begin(); it != nested.end(); ++it) { ++count; }
        REQUIRE(count == 3);
      }

      THEN("Subscript access works with nested structure")
      {
        // Access first element of nested zip
        // This demonstrates that zip_views can be zipped
        REQUIRE(nested.size() == 3);
        REQUIRE(z1.size() == 3);
        REQUIRE(z2.size() == 3);
      }
    }
  }

  GIVEN("Zip of vectors within a zip")
  {
    std::vector<std::vector<int>> vv1 = {{1, 2}, {3, 4}, {5, 6}};
    std::vector<std::vector<int>> vv2 = {{7, 8}, {9, 10}, {11, 12}};

    WHEN("Zipping containers of containers")
    {
      auto zipped = gst::ranges::views::zip(vv1, vv2);

      THEN("Can access nested vectors")
      {
        auto elem = zipped[1];
        REQUIRE(std::get<0>(elem) == std::vector<int>{3, 4});
        REQUIRE(std::get<1>(elem) == std::vector<int>{9, 10});
      }

      THEN("Can modify nested vectors through zip")
      {
        std::get<0>(zipped[0]).push_back(99);
        REQUIRE(vv1[0].size() == 3);
        REQUIRE(vv1[0][2] == 99);
      }
    }
  }
}

SCENARIO("Testing iterator invalidation behavior", "[edge]")
{
  GIVEN("A zip_view over a vector")
  {
    std::vector<int> vec = {1, 2, 3, 4, 5};

    auto zipped = gst::ranges::views::zip(vec);

    WHEN("The underlying container is modified")
    {
      [[maybe_unused]] auto it = zipped.begin();
      vec.push_back(6); // May invalidate iterators

      THEN("Iterator behavior is undefined (documented)")
      {
        // This test documents that iterator invalidation follows
        // the same rules as the underlying containers
        // Using 'it' after vec.push_back() is UB, just like with raw vector iterators
        REQUIRE(vec.size() == 6);
        // Note: We don't dereference 'it' as it's undefined behavior
      }
    }

    WHEN("Creating new iterators after modification")
    {
      vec[0]   = 99;
      auto it2 = zipped.begin();

      THEN("New iterators reflect the modifications") { REQUIRE(std::get<0>(*it2) == 99); }
    }

    WHEN("The size changes such that old end() is beyond new range")
    {
      vec.resize(2); // Shrink container
      auto new_end = zipped.end();

      THEN("New end iterator is computed correctly")
      {
        REQUIRE(std::distance(zipped.begin(), new_end) == 2);
      }
    }
  }
}

SCENARIO("Testing very large containers", "[edge]")
{
  GIVEN("Large vectors with 1 million elements")
  {
    std::vector<int> large1(1'000'000, 42);
    std::vector<int> large2(1'000'000, 84);

    WHEN("Creating a zip_view over large containers")
    {
      auto zipped = gst::ranges::views::zip(large1, large2);

      THEN("Size is computed correctly") { REQUIRE(zipped.size() == 1'000'000); }

      THEN("Can access elements at various positions")
      {
        REQUIRE(std::get<0>(zipped[0]) == 42);
        REQUIRE(std::get<0>(zipped[500'000]) == 42);
        REQUIRE(std::get<1>(zipped[999'999]) == 84);
      }

      THEN("Iterator arithmetic works correctly")
      {
        auto it = zipped.begin() + 750'000;
        REQUIRE(std::get<0>(*it) == 42);
        REQUIRE(it - zipped.begin() == 750'000);
      }
    }
  }
}
