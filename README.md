[![codecov](https://codecov.io/gh/GuntramStrecha/zip_view/graph/badge.svg?token=KD7V3790WF)](https://codecov.io/gh/GuntramStrecha/zip_view)
[![CodeQL](https://github.com/GuntramStrecha/zip_view/actions/workflows/codeql-analysis.yml/badge.svg)](https://github.com/GuntramStrecha/zip_view/actions/workflows/codeql-analysis.yml)
[![Benchmarks](https://github.com/GuntramStrecha/zip_view/actions/workflows/benchmark.yml/badge.svg)](https://github.com/GuntramStrecha/zip_view/actions/workflows/benchmark.yml)

# zip_view
C++-11 implementation of std::ranges::zip_view and std::ranges::views::zip

## Compatibility scope

- The primary API follows C++23 `std::ranges::zip_view` / `std::ranges::views::zip`
  semantics, implemented with C++11 language and library facilities.
- `std::vector<bool>` is supported. `value_type` and `reference` for a
  `vector<bool>` component are computed from `std::iterator_traits<Iter>::value_type`
  and `std::iterator_traits<Iter>::reference` respectively.
- Input-only ranges are supported.
- Zero-argument `views::zip()` returns `empty_zip_view`, an always-empty view with
  a bespoke random-access iterator whose `reference` is a prvalue `std::tuple<>`.
  This is behaviorally equivalent to C++23 `views::zip()` for empty range checks,
  though its iterator and reference representations differ from `std::tuple<>*`
  and `std::tuple<>&`.

## API availability

| Member | Requires | Notes |
| --- | --- | --- |
| `size()` | every component view is sized | `std::list` counts as sized; `std::forward_list` and other unsized ranges do not. |
| `operator[]` | every component iterator is random-access | C++23 parity. |
| `back()` | every component iterator is random-access and every component view is common | C++23 parity; for example `zip(vector, list)` has no `back()`. |
| `front()` | non-empty view | Available for non-const zips; the const overload follows const-iteration support. On input-only zips this is a documented extension because `std::ranges::view_interface::front` requires `forward_range`. |
| `explicit operator bool()` | always available | C++23 parity via `std::ranges::view_interface`; true when the zip is non-empty. |

## Examples

- Looping over multiple containers of different types:
  ```cpp
  #include "zip_view.hpp"

  #include <array>
  #include <cstddef>
  #include <deque>
  #include <forward_list>
  #include <iostream>
  #include <list>
  #include <string>
  #include <tuple>
  #include <vector>

  template <std::size_t I, std::size_t N>
  struct tuple_printer
  {
    template <typename Tuple>
    static void print(Tuple const& tuple)
    {
      std::cout << std::get<I>(tuple) << ' ';
      tuple_printer<I + 1, N>::print(tuple);
    }
  };

  template <std::size_t N>
  struct tuple_printer<N, N>
  {
    template <typename Tuple>
    static void print(Tuple const&)
    {}
  };

  // Main function to print the tuple
  template <typename... Args>
  void print_tuple(std::tuple<Args...> const& tuple)
  {
    tuple_printer<0, sizeof...(Args)>::print(tuple);
    std::cout << '\n';
  }

  int main()
  {
    std::array<int, 3>       a_3 = {1, 2, 3};
    std::list<double>        l_5 = {1.1, 2.2, 3.3, 4.4, 5.5};
    std::deque<bool>         d_7 = {true, false, true, false, true, false, true};
    std::forward_list<char>  f_6 = {'a', 'b', 'c', 'd', 'e', 'f'};
    std::vector<std::string> v_4 = {"one", "two", "three", "four"};

    for (auto const iter_tuple : gst::ranges::views::zip(a_3, l_5, d_7, f_6, v_4))
    {
      print_tuple(iter_tuple);
    }

  // 1 1.1 1 a one
  // 2 2.2 0 b two
  // 3 3.3 1 c three
  }
  ```
- When all containers are random-access, you can use `std::sort` directly on the zipped view:
  ```cpp
  #include "zip_view.hpp"
  #include <algorithm>
  #include <tuple>
  #include <vector>

  struct less_by_first
  {
    template <typename Lhs, typename Rhs>
    bool operator()(Lhs const& lhs, Rhs const& rhs) const
    {
      return std::get<0>(lhs) < std::get<0>(rhs);
    }
  };

  int main()
  {
    std::vector<int>    keys   = {3, 1, 2};
    std::vector<double> values = {30.0, 10.0, 20.0};

    auto zipped = gst::ranges::views::zip(keys, values);

    std::sort(zipped.begin(), zipped.end(), less_by_first());

    // keys:   {1, 2, 3}
    // values: {10.0, 20.0, 30.0}
  }
  ```

## Algorithms

- C++23 ranges algorithms such as `std::ranges::sort` and `std::ranges::stable_sort` work on zipped views when the zip iterator models the required iterator category (for sorting algorithms, random-access).
- Classic `std::sort(z.begin(), z.end(), cmp)` works on random-access common zips through the proxy reference type; assigning through `*it` writes through to every zipped component.
- If a `std::list` or `std::forward_list` is part of the zip, the iterator category is weaker than random-access, so sorting algorithms that require random-access iterators are unavailable; sort the containers separately or materialize the data.

## Requirements
- C++-11 for the examples
- C++-23 for the tests (`Catch2`)
- C++-23 for the benchmarks (for comparing to `std::ranges::zip_view`)

## Build
```bash
mkdir build
cd build
cmake ..
make
```
By default tests and examples are built, and benchmarks are disabled. Configure options:
- `-DZIP_VIEW_BUILD_TESTS=ON` (default: `ON`) builds the test targets and fetches Catch2.
- `-DZIP_VIEW_BUILD_EXAMPLES=ON` (default: `ON`) builds the C++11 examples.
- `-DZIP_VIEW_BUILD_BENCHMARKS=ON` (default: `OFF`) builds the benchmark target and fetches Google Benchmark.

## Iterator Category

`gst::ranges::zip_view` adapts its iterator category to the weakest underlying range, similar to `std::ranges::zip_view`:

- **Random Access Iterator**: When all underlying ranges are random-access (e.g., `std::vector`, `std::array`, `std::deque`)
- **Bidirectional Iterator**: When all underlying ranges are at least bidirectional (e.g., `std::list`)
- **Forward Iterator**: When all underlying ranges are at least forward and at least one is only forward (e.g., `std::forward_list`)
- **Input Iterator**: When any underlying range is input-only (single-pass). Operations that require multipass traversal (`--`, `+=`, `-=`, `operator[]`, and ordering comparisons) are not available.

This allows algorithms like `std::sort` to work directly on the zipped view when all underlying ranges support random access. Input-only ranges are supported for single-pass iteration.

## Benchmarks

The project includes comprehensive benchmarks comparing `gst::ranges::views::zip` with `std::ranges::views::zip` (C++23):

### Benchmark History
View the [benchmark history dashboard](https://guntramstrecha.github.io/zip_view/dev/bench/) to track performance over time.

### Running Benchmarks Locally
```bash
cmake -B build -DZIP_VIEW_BUILD_BENCHMARKS=ON
cmake --build build --target ZipViewBenchmark
./build/benchmarks/ZipViewBenchmark
```
