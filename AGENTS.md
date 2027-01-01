# AGENTS.md

## Project Shape

- Purpose: backport C++23 `std::ranges::zip_view` / `std::ranges::views::zip` behavior to a C++11-compatible header.
- Header-only implementation lives in `include/zip_view.hpp`.
- CMake mainly builds verification targets: `ZipViewTests`, `ZipViewExamples`, and `ZipViewBenchmark`.
- Keep `include/zip_view.hpp` and `examples/` C++11-compatible; tests and benchmarks may use C++23.

## Commands

- Configure debug tests: `cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug`
- Build tests only: `cmake --build build --target ZipViewTests --parallel`
- Run tests: `ctest --test-dir build --output-on-failure`
- Run one Catch2 filter: `./build/tests/ZipViewTests "[temporaries]"` or `./build/tests/ZipViewTests "zip_view iterator category*"`
- Build examples: `cmake --build build --target ZipViewExamples --parallel`
- Format C++ sources: `cmake --build build --target clang-format` or `pre-commit run -a`
- Manual clang-tidy: configure with compile commands, then `clang-tidy -p build path/to/file.cpp`.
- Benchmarks should use Release: `cmake -S . -B build-release -DCMAKE_BUILD_TYPE=Release -DZIP_VIEW_BUILD_BENCHMARKS=ON && cmake --build build-release --target ZipViewBenchmark && ./build-release/benchmarks/ZipViewBenchmark`

## Verification Notes

- CI treats warnings as errors: GCC/Clang use `-Werror`, MSVC uses `/WX`; Clang also uses `-Weverything` with a few suppressions.
- Tests fetch Catch2 v3.8.0 via CMake `FetchContent`; benchmarks fetch Google Benchmark v1.9.1.
- Coverage is optional: configure with `-DCODE_COVERAGE=ON`, then build target `coverage` if `gcovr` is available.

## Implementation Gotchas

- Treat C++23 `std::ranges::zip_view` as the behavioral model, but implement with C++11 language/library facilities.
- Do not use C++14+ conveniences in `include/zip_view.hpp` or `examples/`; existing C++11 substitutes include custom `index_sequence` and SFINAE patterns.
- `gst::ranges::views::zip(...)` stores lvalues through `detail::ref_view` and rvalues through `detail::owning_view`; preserve C++23-like temporary/lvalue behavior and run `[temporaries]` tests when touching storage.
- Iteration stops at the shortest underlying range, matching C++23 `zip_view`.
- For non-random-access ranges, `size()` and `end()` are O(n); avoid adding code that repeatedly recomputes `end()` in hot paths.
- Iterator category is the weakest underlying category; random-access operations are only enabled for random-access zip views.
- `operator*()` returns tuples of references, and `iter_swap` swaps elements component-wise to support algorithms such as sorting random-access zipped ranges.

## Test Style

- Tests may use C++23 specifically so they can compare the C++11 backport against `std::ranges::views::zip`.
- Add tests under `tests/*.cpp` using Catch2 `SCENARIO`/`GIVEN`/`WHEN`/`THEN` and tags like `[temporaries]`, `[algorithms]`, `[iterator_category]`.
- Prefer focused tests that verify one behavior; compare against C++23 `std::ranges::views::zip` whenever practical.
