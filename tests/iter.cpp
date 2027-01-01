#include "zip_view.hpp"

#ifdef __clang__
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wunsafe-buffer-usage"
#include <catch2/catch_test_macros.hpp>
#pragma clang diagnostic pop
#else
#include <catch2/catch_test_macros.hpp>
#endif
#include <catch2/catch_approx.hpp>

#include <array>
#include <deque>
#include <forward_list>
#include <iterator>
#include <list>
#include <ranges>
#include <type_traits>
#include <utility>
#include <vector>

namespace
{
template <typename T, typename = void>
struct has_plus_equals : std::false_type
{};

template <typename T>
struct has_plus_equals<T, std::void_t<decltype(std::declval<T&>() += 1)>> : std::true_type
{};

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
struct has_iterator_subtraction : std::false_type
{};

template <typename T>
struct has_iterator_subtraction<
  T,
  std::void_t<decltype(std::declval<T const&>() - std::declval<T const&>())>> : std::true_type
{};
} // namespace

SCENARIO("zip_view iterator category is computed from weakest underlying iterator",
         "[iterator_category]")
{
  GIVEN("Two vectors (random access containers)")
  {
    std::vector<int>    vec1 = {1, 2, 3};
    std::vector<double> vec2 = {4.0, 5.0, 6.0};

    WHEN("we create a zip_view over them")
    {
      auto zipped         = gst::ranges::views::zip(vec1, vec2);
      using iterator_type = decltype(zipped.begin());
      using category      = typename std::iterator_traits<iterator_type>::iterator_category;

      THEN("the iterator category should be random_access_iterator_tag")
      {
        STATIC_REQUIRE(std::is_same<category, std::random_access_iterator_tag>::value);
      }
    }
  }

  GIVEN("Three random access containers (vector, array, deque)")
  {
    std::vector<int>   vec = {1, 2, 3};
    std::array<int, 3> arr = {4, 5, 6};
    std::deque<int>    deq = {7, 8, 9};

    WHEN("we create a zip_view over them")
    {
      auto zipped         = gst::ranges::views::zip(vec, arr, deq);
      using iterator_type = decltype(zipped.begin());
      using category      = typename std::iterator_traits<iterator_type>::iterator_category;

      THEN("the iterator category should be random_access_iterator_tag")
      {
        STATIC_REQUIRE(std::is_same<category, std::random_access_iterator_tag>::value);
      }
    }
  }

  GIVEN("A vector and a list (bidirectional container)")
  {
    std::vector<int>  vec = {1, 2, 3};
    std::list<double> lst = {4.0, 5.0, 6.0};

    WHEN("we create a zip_view over them")
    {
      auto zipped         = gst::ranges::views::zip(vec, lst);
      using iterator_type = decltype(zipped.begin());
      using category      = typename std::iterator_traits<iterator_type>::iterator_category;

      THEN("the iterator category should be bidirectional_iterator_tag")
      {
        STATIC_REQUIRE(std::is_same<category, std::bidirectional_iterator_tag>::value);
      }
    }
  }

  GIVEN("Two lists (bidirectional containers)")
  {
    std::list<int>    lst1 = {1, 2, 3};
    std::list<double> lst2 = {4.0, 5.0, 6.0};

    WHEN("we create a zip_view over them")
    {
      auto zipped         = gst::ranges::views::zip(lst1, lst2);
      using iterator_type = decltype(zipped.begin());
      using category      = typename std::iterator_traits<iterator_type>::iterator_category;

      THEN("the iterator category should be bidirectional_iterator_tag")
      {
        STATIC_REQUIRE(std::is_same<category, std::bidirectional_iterator_tag>::value);
      }
    }
  }

  GIVEN("A vector and a forward_list (forward container)")
  {
    std::vector<int>       vec  = {1, 2, 3};
    std::forward_list<int> flst = {4, 5, 6};

    WHEN("we create a zip_view over them")
    {
      auto zipped         = gst::ranges::views::zip(vec, flst);
      using iterator_type = decltype(zipped.begin());
      using category      = typename std::iterator_traits<iterator_type>::iterator_category;

      THEN("the iterator category should be forward_iterator_tag")
      {
        STATIC_REQUIRE(std::is_same<category, std::forward_iterator_tag>::value);
      }
    }
  }

  GIVEN("A vector, list, and forward_list")
  {
    std::vector<int>       vec  = {1, 2, 3};
    std::list<double>      lst  = {4.0, 5.0, 6.0};
    std::forward_list<int> flst = {7, 8, 9};

    WHEN("we create a zip_view over them")
    {
      auto zipped         = gst::ranges::views::zip(vec, lst, flst);
      using iterator_type = decltype(zipped.begin());
      using category      = typename std::iterator_traits<iterator_type>::iterator_category;

      THEN("the iterator category should be forward_iterator_tag (weakest)")
      {
        STATIC_REQUIRE(std::is_same<category, std::forward_iterator_tag>::value);
      }
    }
  }
}

SCENARIO("zip_view iterator += is available only for random-access components",
         "[iterator_category]")
{
  using vector_iterator = decltype(gst::ranges::views::zip(std::declval<std::vector<int>&>(),
                                                           std::declval<std::vector<int>&>())
                                     .begin());
  using list_iterator   = decltype(gst::ranges::views::zip(std::declval<std::vector<int>&>(),
                                                         std::declval<std::list<double>&>())
                                   .begin());

  STATIC_REQUIRE(has_plus_equals<vector_iterator>::value);
  STATIC_REQUIRE(!has_plus_equals<list_iterator>::value);
}

SCENARIO("zip_view random access iterator operations", "[random_access]")
{
  GIVEN("Two vectors")
  {
    std::vector<int>    vec1 = {1, 2, 3, 4, 5};
    std::vector<double> vec2 = {10.0, 20.0, 30.0, 40.0, 50.0};

    auto zipped = gst::ranges::views::zip(vec1, vec2);
    auto it     = zipped.begin();
    auto end    = zipped.end();

    THEN("we can use operator++")
    {
      ++it;
      REQUIRE(std::get<0>(*it) == 2);
    }

    THEN("we can use operator++(int) post-increment")
    {
      auto it_prev = it++;
      REQUIRE(std::get<0>(*it_prev) == 1);
      REQUIRE(std::get<0>(*it) == 2);
    }

    THEN("we can use operator+")
    {
      auto it2 = it + 2;
      REQUIRE(std::get<0>(*it2) == 3);
      REQUIRE(std::get<1>(*it2) == Catch::Approx(30.0));
    }

    THEN("we can use n + iterator")
    {
      auto it2 = 3 + it;
      REQUIRE(std::get<0>(*it2) == 4);
      REQUIRE(std::get<1>(*it2) == Catch::Approx(40.0));
    }

    THEN("we can use operator-")
    {
      auto it2 = end - 2;
      REQUIRE(std::get<0>(*it2) == 4);
      REQUIRE(std::get<1>(*it2) == Catch::Approx(40.0));
    }

    THEN("we can calculate distance with operator- between iterators") { REQUIRE(end - it == 5); }

    THEN("we can use operator[]")
    {
      REQUIRE(std::get<0>(it[0]) == 1);
      REQUIRE(std::get<0>(it[2]) == 3);
      REQUIRE(std::get<1>(it[4]) == Catch::Approx(50.0));
    }

    THEN("we can use operator+=")
    {
      auto it2  = it;
      it2      += 3;
      REQUIRE(std::get<0>(*it2) == 4);
    }

    THEN("we can use operator-=")
    {
      auto it2  = end;
      it2      -= 2;
      REQUIRE(std::get<0>(*it2) == 4);
    }

    THEN("we can use relational operators <")
    {
      auto it2 = it + 2;
      REQUIRE(it < it2);
    }

    THEN("we can use relational operators >")
    {
      auto it2 = it + 2;
      REQUIRE(it2 > it);
    }

    THEN("we can use relational operators <=")
    {
      auto it2 = it + 2;
      REQUIRE(it <= it2);
      REQUIRE(it <= it);
    }

    THEN("we can use relational operators >=")
    {
      auto it2 = it + 2;
      REQUIRE(it2 >= it);
      REQUIRE(it >= it);
    }
  }
}

SCENARIO("zip_view iterator default constructor", "[iterator]")
{
  GIVEN("A zip_view over two vectors")
  {
    std::vector<int>    vec1 = {1, 2, 3};
    std::vector<double> vec2 = {10.0, 20.0, 30.0};

    auto zipped = gst::ranges::views::zip(vec1, vec2);

    THEN("we can default construct an iterator")
    {
      typename decltype(zipped)::iterator it1;
      typename decltype(zipped)::iterator it2;
      REQUIRE(it1 == it2);
    }
  }
}

SCENARIO("zip_view iterator inequality comparison", "[iterator]")
{
  GIVEN("A zip_view over three vectors")
  {
    std::vector<int>  vec1 = {1, 2, 3, 4, 5};
    std::vector<char> vec2 = {'a', 'b', 'c', 'd', 'e'};
    std::vector<int>  vec3 = {10, 20, 30, 40, 50};

    auto zipped = gst::ranges::views::zip(vec1, vec2, vec3);

    THEN("iterators at different positions compare unequal")
    {
      auto it1 = zipped.begin();
      auto it2 = zipped.begin();
      ++it2;

      REQUIRE(it1 != it2);
      REQUIRE_FALSE(it1 == it2);
    }

    THEN("iterators at far apart positions compare unequal")
    {
      auto it1 = zipped.begin();
      auto it2 = zipped.begin();
      ++it2;
      ++it2;
      ++it2;

      REQUIRE(it1 != it2);
    }
  }
}

SCENARIO("zip_view bidirectional iterator operations", "[bidirectional]")
{
  GIVEN("Two lists")
  {
    std::list<int>    lst1 = {1, 2, 3, 4, 5};
    std::list<double> lst2 = {10.0, 20.0, 30.0, 40.0, 50.0};

    auto zipped = gst::ranges::views::zip(lst1, lst2);
    auto it     = zipped.begin();

    THEN("we can use operator++")
    {
      ++it;
      REQUIRE(std::get<0>(*it) == 2);
    }

    THEN("we can use operator++(int)")
    {
      auto it_prev = it++;
      REQUIRE(std::get<0>(*it_prev) == 1);
      REQUIRE(std::get<0>(*it) == 2);
    }

    THEN("we can use operator--")
    {
      ++it;
      ++it;
      --it;
      REQUIRE(std::get<0>(*it) == 2);
    }

    THEN("we can use operator--(int)")
    {
      ++it;
      ++it;
      auto it_prev = it--;
      REQUIRE(std::get<0>(*it_prev) == 3);
      REQUIRE(std::get<0>(*it) == 2);
    }
  }
}

SCENARIO("Testing std::advance and std::distance with zip_view iterators", "[iterator]")
{
  GIVEN("A zip_view over random-access containers")
  {
    std::vector<int>    vec1 = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10};
    std::vector<double> vec2 = {1.1, 2.2, 3.3, 4.4, 5.5, 6.6, 7.7, 8.8, 9.9, 10.1};

    auto zipped = gst::ranges::views::zip(vec1, vec2);

    WHEN("Using std::advance with positive offset")
    {
      auto it = zipped.begin();
      std::advance(it, 5);

      THEN("Iterator is advanced correctly")
      {
        REQUIRE(std::get<0>(*it) == 6);
        REQUIRE(std::get<1>(*it) == Catch::Approx(6.6));
      }
    }

    WHEN("Using std::advance with negative offset")
    {
      auto it = zipped.end();
      std::advance(it, -3);

      THEN("Iterator is moved backward correctly")
      {
        REQUIRE(std::get<0>(*it) == 8);
        REQUIRE(std::get<1>(*it) == Catch::Approx(8.8));
      }
    }

    WHEN("Using std::advance with zero offset")
    {
      auto it  = zipped.begin() + 4;
      auto pos = std::get<0>(*it);
      std::advance(it, 0);

      THEN("Iterator position remains unchanged") { REQUIRE(std::get<0>(*it) == pos); }
    }

    WHEN("Using std::distance between iterators")
    {
      auto it1  = zipped.begin() + 2;
      auto it2  = zipped.begin() + 7;
      auto dist = std::distance(it1, it2);

      THEN("Distance is calculated correctly") { REQUIRE(dist == 5); }
    }

    WHEN("Using std::distance from begin to end")
    {
      auto dist = std::distance(zipped.begin(), zipped.end());

      THEN("Distance equals size") { REQUIRE(dist == static_cast<std::ptrdiff_t>(zipped.size())); }
    }
  }

  GIVEN("A zip_view over bidirectional containers")
  {
    std::list<int>    lst1 = {10, 20, 30, 40, 50};
    std::list<double> lst2 = {1.1, 2.2, 3.3, 4.4, 5.5};

    auto zipped = gst::ranges::views::zip(lst1, lst2);

    WHEN("Using std::advance forward on bidirectional iterator")
    {
      auto it = zipped.begin();
      std::advance(it, 3);

      THEN("Iterator advances correctly") { REQUIRE(std::get<0>(*it) == 40); }
    }

    WHEN("Using std::advance backward on bidirectional iterator")
    {
      auto it = zipped.begin();
      std::advance(it, 4);
      std::advance(it, -1);

      THEN("Iterator moves backward correctly") { REQUIRE(std::get<0>(*it) == 40); }
    }

    WHEN("Using std::distance on bidirectional iterator")
    {
      auto dist = std::distance(zipped.begin(), zipped.end());

      THEN("Distance is computed (O(n) for bidirectional)") { REQUIRE(dist == 5); }
    }
  }

  GIVEN("A zip_view over forward containers")
  {
    std::forward_list<int> flst1 = {100, 200, 300};
    std::forward_list<int> flst2 = {10, 20, 30};

    auto zipped = gst::ranges::views::zip(flst1, flst2);

    WHEN("Using std::advance forward on forward iterator")
    {
      auto it = zipped.begin();
      std::advance(it, 2);

      THEN("Iterator advances correctly")
      {
        REQUIRE(std::get<0>(*it) == 300);
        REQUIRE(std::get<1>(*it) == 30);
      }
    }

    WHEN("Using std::distance on forward iterator")
    {
      auto dist = std::distance(zipped.begin(), zipped.end());

      THEN("Distance is computed (O(n) for forward)") { REQUIRE(dist == 3); }
    }
  }
}

SCENARIO("Testing iterator copy and move semantics", "[iterator]")
{
  GIVEN("A zip_view over two vectors")
  {
    std::vector<int>  vec1 = {1, 2, 3, 4, 5};
    std::vector<char> vec2 = {'a', 'b', 'c', 'd', 'e'};

    auto zipped = gst::ranges::views::zip(vec1, vec2);

    WHEN("Copy constructing an iterator")
    {
      auto it1 = zipped.begin() + 2;
      auto it2 = it1; // Copy

      THEN("Both iterators point to the same element")
      {
        REQUIRE((*it1 == *it2));
        REQUIRE(it1 == it2);
      }

      THEN("Modifying one iterator doesn't affect the other's position")
      {
        ++it1;
        REQUIRE(it1 != it2);
        REQUIRE(std::get<0>(*it1) == 4);
        REQUIRE(std::get<0>(*it2) == 3);
      }
    }

    WHEN("Copy assigning an iterator")
    {
      auto it1 = zipped.begin() + 1;
      auto it2 = zipped.begin() + 3;
      it2      = it1; // Copy assign

      THEN("Both iterators point to the same element")
      {
        REQUIRE(it1 == it2);
        REQUIRE(std::get<0>(*it2) == 2);
      }
    }

    WHEN("Move constructing an iterator")
    {
      auto it1 = zipped.begin() + 2;
      auto val = std::get<0>(*it1);
      auto it2 = std::move(it1); // Move

      THEN("Moved-to iterator has correct value") { REQUIRE(std::get<0>(*it2) == val); }
    }

    WHEN("Move assigning an iterator")
    {
      auto it1 = zipped.begin() + 4;
      auto it2 = zipped.begin();
      it2      = std::move(it1); // Move assign

      THEN("Moved-to iterator points to original position") { REQUIRE(std::get<0>(*it2) == 5); }
    }
  }
}

SCENARIO("Testing default constructed iterators", "[iterator]")
{
  GIVEN("Default constructed iterators")
  {
    using zip_t = decltype(gst::ranges::views::zip(std::vector<int>{}, std::vector<char>{}));

    WHEN("Two iterators are default constructed")
    {
      typename zip_t::iterator it1;
      typename zip_t::iterator it2;

      THEN("They compare equal") { REQUIRE(it1 == it2); }

      THEN("They are not not-equal") { REQUIRE_FALSE(it1 != it2); }
    }

    WHEN("Default constructed const_iterator")
    {
      typename zip_t::const_iterator<> cit1;
      typename zip_t::const_iterator<> cit2;

      THEN("They compare equal") { REQUIRE(cit1 == cit2); }
    }
  }
}

SCENARIO("Testing iterator edge cases with arithmetic", "[iterator]")
{
  GIVEN("A zip_view over random-access containers")
  {
    std::vector<int> vec1 = {10, 20, 30, 40, 50};
    std::vector<int> vec2 = {1, 2, 3, 4, 5};

    auto zipped = gst::ranges::views::zip(vec1, vec2);

    WHEN("Adding zero to an iterator")
    {
      auto it1 = zipped.begin() + 2;
      auto it2 = it1 + 0;

      THEN("Iterator position is unchanged")
      {
        REQUIRE(it1 == it2);
        REQUIRE(std::get<0>(*it2) == 30);
      }
    }

    WHEN("Subtracting zero from an iterator")
    {
      auto it1 = zipped.begin() + 3;
      auto it2 = it1 - 0;

      THEN("Iterator position is unchanged")
      {
        REQUIRE(it1 == it2);
        REQUIRE(std::get<0>(*it2) == 40);
      }
    }

    WHEN("Computing distance from iterator to itself")
    {
      auto it   = zipped.begin() + 2;
      auto dist = it - it;

      THEN("Distance is zero") { REQUIRE(dist == 0); }
    }

    WHEN("Adding and subtracting same value")
    {
      auto it1 = zipped.begin() + 1;
      auto it2 = (it1 + 3) - 3;

      THEN("Iterator returns to original position") { REQUIRE(it1 == it2); }
    }

    WHEN("Using negative subscript offset from end")
    {
      auto it  = zipped.end();
      it      -= 1;

      THEN("Can access last element") { REQUIRE(std::get<0>(*it) == 50); }
    }
  }
}

namespace
{
// Minimal forward iterator whose ADL iter_swap is potentially throwing. The
// static checks below guard the removal of unconditional noexcept from zip's
// iterators, and the runtime swap exercises the ADL iter_swap path.
struct throwing_swap_iterator
{
  using iterator_category = std::forward_iterator_tag;
  using value_type        = int;
  using difference_type   = std::ptrdiff_t;
  using pointer           = int*;
  using reference         = int&;

  std::array<int, 3>* arr = nullptr;
  std::size_t         idx = 0;

  auto operator*() const -> int& { return (*arr)[idx]; }
  auto operator++() -> throwing_swap_iterator&
  {
    ++idx;
    return *this;
  }
  [[maybe_unused]] auto operator++(int) -> throwing_swap_iterator
  {
    auto tmp = *this;
    ++idx;
    return tmp;
  }
  auto operator==(throwing_swap_iterator const& other) const -> bool
  {
    return arr == other.arr && idx == other.idx;
  }
  [[maybe_unused]] auto operator!=(throwing_swap_iterator const& other) const -> bool
  {
    return !(*this == other);
  }

  [[maybe_unused]] friend void iter_swap(throwing_swap_iterator a,
                                         throwing_swap_iterator b) noexcept(false)
  {
    int const tmp   = (*a.arr)[a.idx];
    (*a.arr)[a.idx] = (*b.arr)[b.idx];
    (*b.arr)[b.idx] = tmp;
  }
};

struct throwing_swap_range
{
  std::array<int, 3>* arr;
  auto                begin() -> throwing_swap_iterator { return {arr, 0}; }
  auto                end() -> throwing_swap_iterator { return {arr, 3}; }
};
} // namespace

SCENARIO("zip_view operations are not unconditionally noexcept", "[iterator]")
{
  GIVEN("A throwing-swap zip and a random-access vector zip")
  {
    std::array<int, 3>  data  = {1, 2, 3};
    throwing_swap_range range = {&data};
    auto                z     = gst::ranges::views::zip(range);

    // Bind the iterators first. begin() and end() have no noexcept, so
    // calling them inside the operand would hide the operator's specifier.
    auto it   = z.begin();
    auto last = z.end();

    STATIC_REQUIRE(!noexcept(iter_swap(it, it)));
    STATIC_REQUIRE(!noexcept(z.empty()));
    STATIC_REQUIRE(!noexcept(static_cast<bool>(z)));
    STATIC_REQUIRE(!noexcept(it == it));
    STATIC_REQUIRE(!noexcept(it != last));

    REQUIRE(it != last);
    REQUIRE(std::get<0>(*it) == 1);

    std::vector<int> left  = {1, 2, 3};
    std::vector<int> right = {4, 5, 6};
    auto             rnd   = gst::ranges::views::zip(left, right);
    auto             ra    = rnd.begin();
    auto             re    = rnd.end();

    STATIC_REQUIRE(!noexcept(ra < re));
    STATIC_REQUIRE(!noexcept(ra > re));
    STATIC_REQUIRE(!noexcept(ra <= re));
    STATIC_REQUIRE(!noexcept(ra >= re));
    REQUIRE(ra != re);

    auto next = it++;
    REQUIRE(std::get<0>(*next) == 1);
    REQUIRE(std::get<0>(*it) == 2);

    WHEN("iter_swap is invoked through the zip iterator")
    {
      iter_swap(next, it);

      THEN("the underlying elements are swapped") { REQUIRE(data == std::array<int, 3>{2, 1, 3}); }
    }
  }
}

namespace
{
struct input_range_iterator
{
  using iterator_category = std::input_iterator_tag;
  using value_type        = int;
  using difference_type   = std::ptrdiff_t;
  using pointer           = int const*;
  using reference         = int const&;

  std::array<int, 3> const* values = nullptr;
  std::size_t               index  = 0;

  [[maybe_unused]] auto operator*() const -> int const& { return (*values)[index]; }
  [[maybe_unused]] auto operator++() -> input_range_iterator&
  {
    ++index;
    return *this;
  }
  [[maybe_unused]] auto operator++(int) -> input_range_iterator
  {
    auto tmp = *this;
    ++index;
    return tmp;
  }
  auto operator==(input_range_iterator const& other) const -> bool
  {
    return values == other.values && index == other.index;
  }
  [[maybe_unused]] auto operator!=(input_range_iterator const& other) const -> bool
  {
    return !(*this == other);
  }
};

struct input_range
{
  std::array<int, 3> const* values;

  [[maybe_unused]] auto begin() const -> input_range_iterator { return {values, 0}; }
  [[maybe_unused]] auto end() const -> input_range_iterator { return {values, 3}; }
};

struct counted_forward_iterator
{
  using iterator_category = std::forward_iterator_tag;
  using value_type        = int;
  using difference_type   = std::ptrdiff_t;
  using pointer           = int const*;
  using reference         = int const&;

  std::array<int, 3> const* values     = nullptr;
  std::size_t               index      = 0;
  int*                      increments = nullptr;

  [[maybe_unused]] auto operator*() const -> int const& { return (*values)[index]; }
  auto                  operator++() -> counted_forward_iterator&
  {
    ++index;
    ++*increments;
    return *this;
  }
  [[maybe_unused]] auto operator++(int) -> counted_forward_iterator
  {
    auto tmp = *this;
    ++*this;
    return tmp;
  }
  auto operator==(counted_forward_iterator const& other) const -> bool
  {
    return values == other.values && index == other.index;
  }
  [[maybe_unused]] auto operator!=(counted_forward_iterator const& other) const -> bool
  {
    return !(*this == other);
  }
};

struct counted_forward_range
{
  std::array<int, 3> const* values;
  int*                      increments;

  auto begin() const -> counted_forward_iterator { return {values, 0, increments}; }
  auto end() const -> counted_forward_iterator { return {values, 3, increments}; }
};

struct random_access_iterator
{
  using iterator_category = std::random_access_iterator_tag;
  using value_type        = int;
  using difference_type   = std::ptrdiff_t;
  using pointer           = int*;
  using reference         = int&;

  std::array<int, 3>* values = nullptr;
  std::size_t         index  = 0;

  [[maybe_unused]] auto operator*() const -> int& { return (*values)[index]; }
};

struct const_forward_iterator
{
  using iterator_category = std::forward_iterator_tag;
  using value_type        = int;
  using difference_type   = std::ptrdiff_t;
  using pointer           = int const*;
  using reference         = int const&;

  std::array<int, 3> const* values = nullptr;
  std::size_t               index  = 0;

  [[maybe_unused]] auto operator*() const -> int const& { return (*values)[index]; }
};

struct asymmetric_range
{
  std::array<int, 3> data = {{1, 2, 3}};

  [[maybe_unused]] auto begin() -> random_access_iterator { return {&data, 0}; }
  [[maybe_unused]] auto end() -> random_access_iterator { return {&data, 3}; }
  [[maybe_unused]] auto begin() const -> const_forward_iterator { return {&data, 0}; }
  [[maybe_unused]] auto end() const -> const_forward_iterator { return {&data, 3}; }
};
} // namespace

SCENARIO("zip_view over an input range has input iterator category", "[iterator_category]")
{
  GIVEN("A zip_view over an input-only range")
  {
    std::array<int, 3> values = {{1, 2, 3}};
    auto               zipped = gst::ranges::views::zip(input_range{&values});

    WHEN("we inspect the iterator category")
    {
      using iterator_type = decltype(zipped.begin());
      using category      = typename std::iterator_traits<iterator_type>::iterator_category;

      THEN("the category is input_iterator_tag")
      {
        STATIC_REQUIRE(std::is_same<category, std::input_iterator_tag>::value);
      }
    }
  }
}

SCENARIO("zip_view end() does not traverse forward ranges", "[iterator]")
{
  GIVEN("A forward range whose iterator counts increments")
  {
    std::array<int, 3>    values     = {{1, 2, 3}};
    int                   increments = 0;
    counted_forward_range range      = {&values, &increments};

    auto zipped = gst::ranges::views::zip(range);

    WHEN("end() is called")
    {
      auto last = zipped.end();

      THEN("no underlying iterator is incremented")
      {
        REQUIRE(increments == 0);
        REQUIRE(last == zipped.end());
      }
    }

    WHEN("empty() is called")
    {
      THEN("no underlying iterator is incremented")
      {
        REQUIRE_FALSE(zipped.empty());
        REQUIRE(increments == 0);
      }
    }

    WHEN("the iterator is advanced")
    {
      auto it = zipped.begin();
      ++it;

      THEN("the increment counter increases")
      {
        REQUIRE(increments == 1);
        REQUIRE(it != zipped.end());
      }
    }
  }
}

SCENARIO("zip_view const iteration follows the range's const iterators", "[iterator_category]")
{
  GIVEN("A range with random-access mutable iterators and forward-only const iterators")
  {
    auto zipped = gst::ranges::views::zip(asymmetric_range{});

    WHEN("we inspect mutable and const iterator categories")
    {
      using iterator_type       = decltype(zipped)::iterator;
      using const_iterator_type = decltype(zipped)::const_iterator<>;
      using mutable_category    = typename std::iterator_traits<iterator_type>::iterator_category;
      using const_category = typename std::iterator_traits<const_iterator_type>::iterator_category;

      THEN("mutable iteration is random access")
      {
        STATIC_REQUIRE(std::is_same<mutable_category, std::random_access_iterator_tag>::value);
      }

      THEN("const iteration is forward only")
      {
        STATIC_REQUIRE(std::is_same<const_category, std::forward_iterator_tag>::value);
      }
    }
  }
}

namespace
{
template <typename T, typename = void>
struct has_mutable_back : std::false_type
{};

template <typename T>
struct has_mutable_back<T, std::void_t<decltype(std::declval<T&>().back())>> : std::true_type
{};

template <typename T, typename = void>
struct has_const_back : std::false_type
{};

template <typename T>
struct has_const_back<T, std::void_t<decltype(std::declval<T const&>().back())>> : std::true_type
{};
} // namespace

SCENARIO("zip_view back() is unavailable on the sentinel path", "[iterator][back]")
{
  GIVEN("a zip_view over a vector and a shorter list")
  {
    std::vector<int> vec    = {1, 2, 3};
    std::list<char>  lst    = {'a', 'b'};
    auto             zipped = gst::ranges::views::zip(vec, lst);

    THEN("mutable and const back() are ill-formed")
    {
      STATIC_REQUIRE(!has_mutable_back<decltype(zipped)>::value);
      STATIC_REQUIRE(!has_const_back<decltype(zipped)>::value);
    }
  }

  GIVEN("a zip_view with an empty vector and a non-empty list")
  {
    std::vector<int> empty;
    std::list<int>   lst    = {1, 2};
    auto             zipped = gst::ranges::views::zip(empty, lst);

    THEN("mutable and const back() are ill-formed")
    {
      STATIC_REQUIRE(!has_mutable_back<decltype(zipped)>::value);
      STATIC_REQUIRE(!has_const_back<decltype(zipped)>::value);
    }
  }
}

SCENARIO("zip_view back() is available on the cheap path", "[iterator][back]")
{
  GIVEN("a zip_view over unequal-length vectors")
  {
    std::vector<int> first  = {1, 2, 3};
    std::vector<int> second = {4, 5};
    auto             zipped = gst::ranges::views::zip(first, second);

    THEN("mutable and const back() are well-formed")
    {
      STATIC_REQUIRE(has_mutable_back<decltype(zipped)>::value);
      STATIC_REQUIRE(has_const_back<decltype(zipped)>::value);
    }

    WHEN("back() is called on the mutable zip_view")
    {
      auto last = zipped.back();

      THEN("it returns the lockstep-last elements")
      {
        REQUIRE(std::get<0>(last) == 2);
        REQUIRE(std::get<1>(last) == 5);
      }
    }

    WHEN("back() is called on a const zip_view")
    {
      auto const& const_zipped = zipped;
      auto        last         = const_zipped.back();

      THEN("it returns the lockstep-last elements")
      {
        REQUIRE(std::get<0>(last) == 2);
        REQUIRE(std::get<1>(last) == 5);
      }
    }
  }
}

SCENARIO("zip_view over iota views keeps random access category", "[iterator_category]")
{
  GIVEN("a zip_view over two bounded iota views")
  {
    auto first  = std::views::iota(0, 5);
    auto second = std::views::iota(10, 15);
    auto zipped = gst::ranges::views::zip(first, second);

    using iterator_type = decltype(zipped.begin());
    using category      = typename std::iterator_traits<iterator_type>::iterator_category;

    THEN("the iterator category is random_access_iterator_tag")
    {
      STATIC_REQUIRE(std::is_same<category, std::random_access_iterator_tag>::value);
    }

    THEN("random-access operations are available")
    {
      STATIC_REQUIRE(has_plus_equals<iterator_type>::value);
      STATIC_REQUIRE(has_subscript<decltype(zipped)>::value);
      STATIC_REQUIRE(has_const_subscript<decltype(zipped)>::value);
    }

    THEN("iteration matches std::ranges::views::zip over the same views")
    {
      auto std_zipped = std::ranges::views::zip(first, second);
      REQUIRE(std::ranges::equal(zipped, std_zipped));
    }

    THEN("operator[] returns the expected elements")
    {
      auto check = [&](auto& view)
      {
        if constexpr (has_subscript<std::remove_cvref_t<decltype(view)>>::value)
        {
          REQUIRE(std::get<0>(view[2]) == 2);
          REQUIRE(std::get<1>(view[2]) == 12);
        }
      };
      check(zipped);
    }
  }

  GIVEN("a zip_view over an iota view and a list")
  {
    auto first  = std::views::iota(0, 5);
    auto second = std::list<int>{10, 11, 12};
    auto zipped = gst::ranges::views::zip(first, second);

    using iterator_type = decltype(zipped.begin());
    using category      = typename std::iterator_traits<iterator_type>::iterator_category;

    THEN("the weakest category wins: bidirectional_iterator_tag")
    {
      STATIC_REQUIRE(std::is_same<category, std::bidirectional_iterator_tag>::value);
      STATIC_REQUIRE(!has_plus_equals<iterator_type>::value);
    }
  }

  GIVEN("a zip_view over an iota view and an input-only range")
  {
    std::array<int, 3> values = {{1, 2, 3}};
    auto               first  = std::views::iota(0, 5);
    auto               zipped = gst::ranges::views::zip(first, input_range{&values});

    using iterator_type = decltype(zipped.begin());
    using category      = typename std::iterator_traits<iterator_type>::iterator_category;

    THEN("the weakest category wins: input_iterator_tag")
    {
      STATIC_REQUIRE(std::is_same<category, std::input_iterator_tag>::value);
      STATIC_REQUIRE(!has_plus_equals<iterator_type>::value);
    }
  }
}

SCENARIO("nested zip of iota views supports operator[]", "[iterator_category][nested]")
{
  GIVEN("named lvalue inner zips over four bounded iota views")
  {
    auto g1 = std::views::iota(0, 5);
    auto g2 = std::views::iota(10, 15);
    auto g3 = std::views::iota(20, 25);
    auto g4 = std::views::iota(30, 35);

    auto inner_a = gst::ranges::views::zip(g1, g2);
    auto inner_b = gst::ranges::views::zip(g3, g4);
    auto nested  = gst::ranges::views::zip(inner_a, inner_b);

    auto std_inner_a = std::ranges::views::zip(g1, g2);
    auto std_inner_b = std::ranges::views::zip(g3, g4);
    auto std_nested  = std::ranges::views::zip(std_inner_a, std_inner_b);

    THEN("the nested zip exposes operator[]")
    {
      STATIC_REQUIRE(has_subscript<decltype(nested)>::value);
    }

    THEN("iteration matches the std nested zip")
    {
      REQUIRE(std::ranges::equal(nested, std_nested));
    }

    THEN("nested operator[] returns the expected components and distance")
    {
      auto check = [&](auto& view)
      {
        if constexpr (has_subscript<std::remove_cvref_t<decltype(view)>>::value)
        {
          auto t  = view[2];
          auto t0 = std::get<0>(t);
          auto t1 = std::get<1>(t);
          REQUIRE(std::get<0>(t0) == 2);
          REQUIRE(std::get<1>(t0) == 12);
          REQUIRE(std::get<0>(t1) == 22);
          REQUIRE(std::get<1>(t1) == 32);
          REQUIRE(view.end() - view.begin() == static_cast<std::ptrdiff_t>(view.size()));
        }
      };
      check(nested);
    }
  }
}

SCENARIO("zip view over iota views takes the cheap end path", "[iterator_category][back]")
{
  GIVEN("a zip_view over two bounded iota views")
  {
    auto first  = std::views::iota(0, 5);
    auto second = std::views::iota(10, 15);
    auto zipped = gst::ranges::views::zip(first, second);

    THEN("mutable and const back() are well-formed")
    {
      STATIC_REQUIRE(has_mutable_back<decltype(zipped)>::value);
      STATIC_REQUIRE(has_const_back<decltype(zipped)>::value);
    }

    THEN("back() returns the lockstep-last elements")
    {
      auto check = [&](auto& view)
      {
        if constexpr (has_mutable_back<std::remove_cvref_t<decltype(view)>>::value)
        {
          auto last = view.back();
          REQUIRE(std::get<0>(last) == 4);
          REQUIRE(std::get<1>(last) == 14);
        }
      };
      check(zipped);
    }

    THEN("const back() returns the lockstep-last elements")
    {
      auto check = [&](auto& view)
      {
        if constexpr (has_const_back<std::remove_cvref_t<decltype(view)>>::value)
        {
          auto const& const_view = view;
          auto        last       = const_view.back();
          REQUIRE(std::get<0>(last) == 4);
          REQUIRE(std::get<1>(last) == 14);
        }
      };
      check(zipped);
    }

    THEN("end() - begin() equals size()")
    {
      auto check = [&](auto& view)
      {
        if constexpr (has_iterator_subtraction<std::remove_cvref_t<decltype(view.begin())>>::value)
        {
          REQUIRE(view.end() - view.begin() == static_cast<std::ptrdiff_t>(view.size()));
        }
      };
      check(zipped);
    }
  }

  GIVEN("a zip_view over an iota view and a list")
  {
    auto first  = std::views::iota(0, 5);
    auto second = std::list<int>{10, 11, 12};
    auto zipped = gst::ranges::views::zip(first, second);

    THEN("mutable and const back() are ill-formed")
    {
      STATIC_REQUIRE(!has_mutable_back<decltype(zipped)>::value);
      STATIC_REQUIRE(!has_const_back<decltype(zipped)>::value);
    }
  }
}

SCENARIO("zip_view over concept-random-access iterators supports negative advance",
         "[iterator_category]")
{
  GIVEN("a zip_view over an iota view and a vector")
  {
    std::vector<int> values = {100, 101, 102, 103, 104, 105, 106, 107, 108, 109};
    auto             zipped = gst::ranges::views::zip(std::views::iota(0, 10), values);

    using iterator_type = decltype(zipped.begin());

    THEN("the iterator supports random-access advance")
    {
      STATIC_REQUIRE(has_plus_equals<iterator_type>::value);
    }

    THEN("operator+=, operator-= and operator- round-trip to the expected element")
    {
      auto check = [&](auto& view)
      {
        if constexpr (has_plus_equals<std::remove_cvref_t<decltype(view.begin())>>::value)
        {
          auto it  = view.begin();
          it      += 4;
          REQUIRE(std::get<0>(*it) == 4);
          REQUIRE(std::get<1>(*it) == 104);

          it -= 2;
          REQUIRE(std::get<0>(*it) == 2);
          REQUIRE(std::get<1>(*it) == 102);

          auto shifted = it - 1;
          REQUIRE(std::get<0>(*shifted) == 1);
          REQUIRE(std::get<1>(*shifted) == 101);

          auto plus_negative = it + (-1);
          REQUIRE(std::get<0>(*plus_negative) == 1);
          REQUIRE(std::get<1>(*plus_negative) == 101);
        }
      };
      check(zipped);
    }
  }

  GIVEN("a single-range zip_view over a vector")
  {
    auto zipped = gst::ranges::views::zip(std::vector<int>{1, 2, 3});

    using category = typename std::iterator_traits<decltype(zipped.begin())>::iterator_category;

    THEN("the category is random_access_iterator_tag, never contiguous_iterator_tag")
    {
      STATIC_REQUIRE(std::is_same<category, std::random_access_iterator_tag>::value);
    }
  }
}

SCENARIO("zip_view over std::array pointer iterators supports the random-access path",
         "[iterator_category]")
{
  GIVEN("a zip_view over two std::array containers")
  {
    std::array<int, 5> first  = {1, 2, 3, 4, 5};
    std::array<int, 5> second = {10, 20, 30, 40, 50};
    auto               zipped = gst::ranges::views::zip(first, second);

    THEN("the iterator category is random_access_iterator_tag")
    {
      using iterator_type = decltype(zipped.begin());
      using category      = typename std::iterator_traits<iterator_type>::iterator_category;
      STATIC_REQUIRE(std::is_same<category, std::random_access_iterator_tag>::value);
    }

    THEN("operator+ lands on the right pointer-backed elements")
    {
      auto shifted = zipped.begin() + 3;
      REQUIRE(std::get<0>(*shifted) == 4);
      REQUIRE(std::get<1>(*shifted) == 40);
    }

    THEN("operator+= advances the pointer-backed components")
    {
      auto it  = zipped.begin();
      it      += 4;
      REQUIRE(std::get<0>(*it) == 5);
      REQUIRE(std::get<1>(*it) == 50);
    }

    THEN("operator-= retreats the pointer-backed components")
    {
      auto it  = zipped.begin();
      it      += 4;
      it      -= 2;
      REQUIRE(std::get<0>(*it) == 3);
      REQUIRE(std::get<1>(*it) == 30);
    }

    THEN("operator[] returns the expected tuple values")
    {
      auto element = zipped[2];
      REQUIRE(std::get<0>(element) == 3);
      REQUIRE(std::get<1>(element) == 30);
    }

    THEN("end() - begin() equals size()")
    {
      REQUIRE(zipped.end() - zipped.begin() == static_cast<std::ptrdiff_t>(zipped.size()));
    }

    THEN("iteration matches std::ranges::views::zip over the same arrays")
    {
      REQUIRE(std::ranges::equal(zipped, std::ranges::views::zip(first, second)));
    }
  }

  GIVEN("a zip_view over a std::array and a C array")
  {
    std::array<int, 3> first     = {1, 2, 3};
    int                second[3] = {10, 20, 30};
    auto               zipped    = gst::ranges::views::zip(first, second);

    THEN("operator[] and pointer advance work for the C array too")
    {
      auto element = zipped[1];
      REQUIRE(std::get<0>(element) == 2);
      REQUIRE(std::get<1>(element) == 20);

      auto it  = zipped.begin();
      it      += 2;
      REQUIRE(std::get<0>(*it) == 3);
      REQUIRE(std::get<1>(*it) == 30);

      it -= 1;
      REQUIRE(std::get<0>(*it) == 2);
      REQUIRE(std::get<1>(*it) == 20);
    }
  }
}
