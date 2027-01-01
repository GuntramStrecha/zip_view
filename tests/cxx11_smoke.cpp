// C++11 smoke test for zip_view.hpp.
//
// The VERY FIRST include must be the public header: this proves the header is
// self-contained (it must compile without any previously included standard
// headers). This file is built as the ZipViewCxx11Smoke target with
// CXX_STANDARD 11 and no Catch2.
//
// Runtime checks use a small check() helper that aborts on failure instead of
// assert(): assert() compiles to nothing under NDEBUG (Release builds), which
// would silently disable all runtime verification and could leave variables
// unused (triggering -Werror builds). Using check() everywhere keeps this
// file deterministic in all build types.

#include "zip_view.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdlib>
#include <deque>
#include <iostream>
#include <list>
#include <tuple>
#include <vector>

static void check(bool const condition, char const* const expression, int const line)
{
  if (!condition)
  {
    std::cerr << "cxx11_smoke:" << line << ": check failed: " << expression << '\n';
    std::abort();
  }
}

#define SMOKE_CHECK(expr) check((expr), #expr, __LINE__)

// Lvalue zip over std::vector<int> (random-access components).
static void smoke_lvalue_vector_zip()
{
  std::vector<int> a = {1, 2, 3};
  std::vector<int> b = {10, 20};

  auto z = gst::ranges::views::zip(a, b);

  SMOKE_CHECK(z.size() == static_cast<std::size_t>(2));
  SMOKE_CHECK(!z.empty());
  SMOKE_CHECK(static_cast<bool>(z));

  auto it = z.begin();
  SMOKE_CHECK(std::get<0>(*it) == 1);
  SMOKE_CHECK(std::get<1>(*it) == 10);
  ++it;
  SMOKE_CHECK(std::get<0>(*it) == 2);
  SMOKE_CHECK(std::get<1>(*it) == 20);
  ++it;
  SMOKE_CHECK(it == z.end());
}

// Lvalue zip over std::list<int> (bidirectional components).
static void smoke_lvalue_list_zip()
{
  std::list<int> a = {1, 2, 3};
  std::list<int> b = {4, 5};

  auto z = gst::ranges::views::zip(a, b);

  SMOKE_CHECK(z.size() == static_cast<std::size_t>(2));

  std::array<int, 2> const expected_a = {{1, 2}};
  std::array<int, 2> const expected_b = {{4, 5}};

  std::size_t count = 0;
  // Cache end(): for non-random-access zips end() is O(n).
  for (auto it = z.begin(), e = z.end(); it != e; ++it)
  {
    SMOKE_CHECK(std::get<0>(*it) == expected_a[count]);
    SMOKE_CHECK(std::get<1>(*it) == expected_b[count]);
    ++count;
  }
  SMOKE_CHECK(count == static_cast<std::size_t>(2));
}

// Lvalue zip over mixed std::deque<int> and std::vector<int>.
static void smoke_mixed_deque_vector_zip()
{
  std::deque<int>  d = {1, 2, 3};
  std::vector<int> v = {10, 20};

  auto z = gst::ranges::views::zip(d, v);

  SMOKE_CHECK(z.size() == static_cast<std::size_t>(2));

  auto it = z.begin();
  auto e  = z.end();
  SMOKE_CHECK(it != e);
  SMOKE_CHECK(std::get<0>(*it) == 1);
  SMOKE_CHECK(std::get<1>(*it) == 10);
  ++it;
  SMOKE_CHECK(std::get<0>(*it) == 2);
  SMOKE_CHECK(std::get<1>(*it) == 20);
  ++it;
  SMOKE_CHECK(it == e);
}

// Zip over temporaries: containers are stored through owning_view.
static void smoke_temporary_zip()
{
  auto z = gst::ranges::views::zip(std::vector<int>{1, 2}, std::vector<int>{3, 4});

  SMOKE_CHECK(z.size() == static_cast<std::size_t>(2));

  auto it = z.begin();
  SMOKE_CHECK(std::get<0>(*it) == 1);
  SMOKE_CHECK(std::get<1>(*it) == 3);
  ++it;
  SMOKE_CHECK(std::get<0>(*it) == 2);
  SMOKE_CHECK(std::get<1>(*it) == 4);
  ++it;
  SMOKE_CHECK(it == z.end());
}

// Const-qualified zip view over lvalue containers (shallow constness).
static void smoke_const_zip_view()
{
  std::vector<int> a = {1, 2, 3};
  std::deque<int>  b = {7, 8, 9};

  auto const z = gst::ranges::views::zip(a, b);

  SMOKE_CHECK(z.size() == static_cast<std::size_t>(3));
  SMOKE_CHECK(!z.empty());
  SMOKE_CHECK(static_cast<bool>(z));

  auto it = z.begin();
  SMOKE_CHECK(std::get<0>(*it) == 1);
  SMOKE_CHECK(std::get<1>(*it) == 7);

  auto f = z.front();
  SMOKE_CHECK(std::get<0>(f) == 1);
  SMOKE_CHECK(std::get<1>(f) == 7);
}

// Zip of two zip views (nested tuples of references).
static void smoke_nested_zip()
{
  std::vector<int> a = {1, 2};
  std::vector<int> b = {3, 4};
  std::vector<int> c = {5, 6};
  std::vector<int> d = {7, 8};

  auto inner1 = gst::ranges::views::zip(a, b);
  auto inner2 = gst::ranges::views::zip(c, d);
  auto outer  = gst::ranges::views::zip(inner1, inner2);

  SMOKE_CHECK(outer.size() == static_cast<std::size_t>(2));

  auto it         = outer.begin();
  auto first_of_1 = std::get<0>(*it);
  auto first_of_2 = std::get<1>(*it);
  SMOKE_CHECK(std::get<0>(first_of_1) == 1);
  SMOKE_CHECK(std::get<1>(first_of_1) == 3);
  SMOKE_CHECK(std::get<0>(first_of_2) == 5);
  SMOKE_CHECK(std::get<1>(first_of_2) == 7);

  ++it;
  SMOKE_CHECK(it != outer.end());
  ++it;
  SMOKE_CHECK(it == outer.end());
}

// Iterator operations: ++ (pre and post), *, ==, !=, and range-based for.
static void smoke_iterator_ops()
{
  std::vector<int> a = {1, 2, 3};
  std::vector<int> b = {4, 5, 6};

  auto z = gst::ranges::views::zip(a, b);

  auto begin_it = z.begin();
  auto end_it   = z.end();
  SMOKE_CHECK(begin_it == z.begin());
  SMOKE_CHECK(begin_it != end_it);

  auto prev = begin_it++;
  SMOKE_CHECK(std::get<0>(*prev) == 1);
  SMOKE_CHECK(std::get<0>(*begin_it) == 2);

  int sum_a = 0;
  int sum_b = 0;
  for (auto elem : z)
  {
    sum_a += std::get<0>(elem);
    sum_b += std::get<1>(elem);
  }
  SMOKE_CHECK(sum_a == 6);
  SMOKE_CHECK(sum_b == 15);
}

// front() on vector and list zips.
static void smoke_front()
{
  std::vector<int> v = {11, 12};
  std::list<int>   l = {21, 22};

  auto zv = gst::ranges::views::zip(v, v);
  auto fv = zv.front();
  SMOKE_CHECK(std::get<0>(fv) == 11);
  SMOKE_CHECK(std::get<1>(fv) == 11);

  auto zl = gst::ranges::views::zip(l, l);
  auto fl = zl.front();
  SMOKE_CHECK(std::get<0>(fl) == 21);
  SMOKE_CHECK(std::get<1>(fl) == 21);
}

// back() ONLY on all-random-access common zips (vector, deque, array).
static void smoke_back_random_access()
{
  std::vector<int> v = {1, 2, 3};
  std::deque<int>  d = {4, 5};

  auto zv = gst::ranges::views::zip(v, d);
  auto bv = zv.back();
  // Lockstep-last element: iteration stops at the shortest range.
  SMOKE_CHECK(std::get<0>(bv) == 2);
  SMOKE_CHECK(std::get<1>(bv) == 5);

  std::array<int, 3> a1 = {{1, 2, 3}};
  std::array<int, 3> a2 = {{4, 5, 6}};

  auto za = gst::ranges::views::zip(a1, a2);
  auto ba = za.back();
  SMOKE_CHECK(std::get<0>(ba) == 3);
  SMOKE_CHECK(std::get<1>(ba) == 6);
}

// operator[] ONLY on all-random-access zips.
static void smoke_subscript_random_access()
{
  std::vector<int> v = {1, 2, 3};
  std::deque<int>  d = {10, 20, 30};

  auto z = gst::ranges::views::zip(v, d);

  auto e0 = z[0];
  auto e1 = z[1];
  auto e2 = z[2];
  SMOKE_CHECK(std::get<0>(e0) == 1);
  SMOKE_CHECK(std::get<1>(e0) == 10);
  SMOKE_CHECK(std::get<0>(e1) == 2);
  SMOKE_CHECK(std::get<1>(e1) == 20);
  SMOKE_CHECK(std::get<0>(e2) == 3);
  SMOKE_CHECK(std::get<1>(e2) == 30);

  // Random-access iterator subscript as well.
  auto it = z.begin();
  auto r1 = it[1];
  SMOKE_CHECK(std::get<0>(r1) == 2);
  SMOKE_CHECK(std::get<1>(r1) == 20);
}

// Assigning through a tuple of references writes to the underlying containers.
static void smoke_assign_through_reference()
{
  std::vector<int> a = {1, 2, 3};
  std::vector<int> b = {4, 5, 6};

  auto z = gst::ranges::views::zip(a, b);

  std::get<0>(*z.begin()) = 7;
  SMOKE_CHECK(a[0] == 7);

  std::get<1>(*z.begin()) = 8;
  SMOKE_CHECK(b[0] == 8);
}

struct smoke_proxy_less
{
  template <typename A, typename B>
  bool operator()(A const& a, B const& b) const
  {
    return std::get<1>(a) < std::get<1>(b);
  }
};

// Proxy assignment and classic std::sort over vector<bool> components in C++11.
static void smoke_proxy_vector_bool()
{
  std::vector<bool> flags  = {false, true, false};
  std::vector<int>  values = {3, 1, 2};

  auto z      = gst::ranges::views::zip(flags, values);
  auto first  = z.begin();
  auto second = first + 1;

  *first = *second;
  SMOKE_CHECK(flags[0]);
  SMOKE_CHECK(values[0] == 1);

  *first = std::make_tuple(false, 42);
  SMOKE_CHECK(!flags[0]);
  SMOKE_CHECK(values[0] == 42);

  std::get<0>(*second) = false;
  SMOKE_CHECK(!flags[1]);

  std::vector<bool> sort_flags  = {false, true, false};
  std::vector<int>  sort_values = {3, 1, 2};
  auto              zs          = gst::ranges::views::zip(sort_flags, sort_values);

  std::sort(zs.begin(), zs.end(), smoke_proxy_less{});
  SMOKE_CHECK(sort_flags[0]);
  SMOKE_CHECK(!sort_flags[1]);
  SMOKE_CHECK(!sort_flags[2]);
  SMOKE_CHECK(sort_values[0] == 1);
  SMOKE_CHECK(sort_values[1] == 2);
  SMOKE_CHECK(sort_values[2] == 3);

  std::vector<bool> swap_flags  = {false, true};
  std::vector<int>  swap_values = {1, 2};
  auto              zw          = gst::ranges::views::zip(swap_flags, swap_values);

  using std::swap;
  swap(*zw.begin(), *(zw.begin() + 1));
  SMOKE_CHECK(swap_flags[0]);
  SMOKE_CHECK(!swap_flags[1]);
  SMOKE_CHECK(swap_values[0] == 2);
  SMOKE_CHECK(swap_values[1] == 1);
}

static void smoke_empty_zip()
{
  auto z = gst::ranges::views::zip();
  SMOKE_CHECK(z.empty());
  SMOKE_CHECK(z.size() == 0);
  SMOKE_CHECK(z.begin() == z.end());
  SMOKE_CHECK(!static_cast<bool>(z));
}

int main()
{
  smoke_lvalue_vector_zip();
  smoke_lvalue_list_zip();
  smoke_mixed_deque_vector_zip();
  smoke_temporary_zip();
  smoke_const_zip_view();
  smoke_nested_zip();
  smoke_iterator_ops();
  smoke_front();
  smoke_back_random_access();
  smoke_subscript_random_access();
  smoke_assign_through_reference();
  smoke_proxy_vector_bool();
  smoke_empty_zip();
  return 0;
}
