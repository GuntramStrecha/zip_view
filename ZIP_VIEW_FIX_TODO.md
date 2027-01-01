# zip_view Fix Todo Plan

This plan is the single source of truth for fixing `gst::ranges::zip_view`.
It incorporates the locked decisions:

- **D1 `std::vector<bool>`**: fully supported (proxy iterators).
- **D2 Classic `std::sort`**: supported via a real proxy reference type.
- **D3 Input ranges**: fully supported (C++23 parity).
- **D4 `explicit operator bool()`**: KEPT. C++23 `std::ranges::zip_view`
  inherits `explicit operator bool()` from `std::ranges::view_interface`
  (verified against libc++). Keeping it is true parity.
- **D5 Iterator size budget**: tag-dispatched. Random-access + common ranges
  keep the cheap pre-clipped end (small iterator, O(1) end); the minimum
  length is computed by iterator subtraction `min(end_i - begin_i)` (O(1),
  also covers C arrays), not by sized-range traits. Everything else uses
  the sentinel design with `cur_` + `end_` + `is_end_`. Note: C++23
  strictly requires random-access + sized for the clipped end; supporting
  random-access common-but-unsized ranges here is a documented mild
  extension.
- **D6 `back()`**: only available on the cheap path (every component
  random-access AND common). C++23 `zip_view` is not a `common_range` for
  e.g. `zip(vector, list)` (verified against libc++), so `back()` does not
  exist there. The sentinel path disables `--` on end iterators:
  decrementing the stored per-component end tuple yields `end_i - 1` per
  component, which is NOT the lockstep-last element for unequal-length
  ranges.

`include/zip_view.hpp` and `examples/` remain C++11. Tests and benchmarks
may use C++23.

## Base verification commands

`[VBASE]` shorthand expands to:

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug
cmake --build build --target ZipViewTests --parallel
ctest --test-dir build --output-on-failure
cmake --build build --target ZipViewExamples --parallel
cmake --build build --target ZipViewCxx11Smoke --parallel   # after Task 2
```

Focused Catch2 tag runs used below:

```bash
./build/tests/ZipViewTests "[temporaries]"
./build/tests/ZipViewTests "[iterator_category]"
./build/tests/ZipViewTests "[algorithms]"
./build/tests/ZipViewTests "[input]"
./build/tests/ZipViewTests "[proxy]"
./build/tests/ZipViewTests "[constraints]"
./build/tests/ZipViewTests "[extension]"
./build/tests/ZipViewTests "[traits]"
```

## Execution order (overview)

1. Foundations and policy — Tasks 1, 2, 3.
2. Trait infrastructure — Tasks 4, 5.
3. Iterator core rewrite (single coherent change) — Task 6.
4. Constraints and API surface — Tasks 7–14.
5. Storage and special members — Tasks 15, 16, 17.
6. Proxy reference type — Task 18.
7. Input-range support — Task 19.
8. Test cleanup — Tasks 20, 21, 22.
9. README and examples — Task 23.
10. CMake/CI hygiene — Tasks 24–31.
11. Final regression pass — Task 32.

Hard dependency ordering:

- Task 5 must precede Task 6 (traits feed iterator rewrite).
- Task 6 must precede Tasks 7–14, 18, 19 (everything else depends on the
  iterator core).
- Task 18 (proxy reference) must precede Task 19 (input ranges) only if
  input ranges use the same reference type; otherwise they are independent.
- Task 15 (`owning_view` move-only) must precede its `[temporaries]`
  test updates (removing copy-of-owning-zip usage).

---

## Task 1: Compatibility policy and upfront decisions

- [x] Priority: P0
- [x] Area: `README.md`, `tests/*.cpp`
- [x] Preconditions: none

### Description

Establish a single source of truth for behavioral scope so every downstream
task references one document.

### Steps

1. Add a "Compatibility scope" section to `README.md` containing exactly
   these points:
   - Primary API follows C++23 `std::ranges::zip_view` /
     `std::ranges::views::zip` semantics, implemented with C++11 language
     and library facilities.
   - `std::vector<bool>` is supported. `value_type` and `reference` for
     a `vector<bool>` component are computed from
     `std::iterator_traits<Iter>::value_type` and
     `std::iterator_traits<Iter>::reference` respectively.
   - Classic `std::sort(z.begin(), z.end(), cmp)` on random-access common
     zips is supported through a proxy reference type implemented in
     Task 18.
   - Input-only ranges are supported (Task 19).
   - `explicit operator bool()` on `zip_view` is KEPT (C++23 parity via
     `std::ranges::view_interface`).
   - `size()` is only available when every component view is sized.
   - `operator[]` is only available when every component iterator is
     random-access.
   - `back()` is only available when every component iterator is
     random-access AND every component view is common (C++23 parity:
     `std::ranges::zip_view` is not a `common_range` for
     `zip(vector, list)`).
   - `std::list` zips KEEP `size()` because `std::list::size()` is O(1)
     since C++11. Only `std::forward_list` (and other non-sized ranges)
     loses `size()`.

2. Scrub tests that encode now-disallowed non-standard usage. Concrete
   replacements:
   - Replace `zip[n]` where any component is not random-access with
     `*std::next(zip.begin(), n)`. Verified sites: `tests/edge.cpp:79,
     101, 136, 203, 228, 300-355` and `tests/temp.cpp:131-134`.
   - Remove `.back()` calls on every zip containing a non-random-access
     or non-common component (C++23 has no `back()` there). Sites to
     remove or convert to all-random-access containers:
     `tests/edge.cpp:199, 226, 406, 445`; `tests/base.cpp:212, 253`;
     `tests/temp.cpp:97, 339`; nested-zip sites `tests/base.cpp:678, 759`
     (verify each at execution time). KEEP `.back()` only on
     all-random-access common zips (vector/deque/array).
   - Remove `size()` expectations on zips containing `std::forward_list`.
     KEEP `size()` expectations for zips containing `std::list`.
   - KEEP all `zip_view::operator bool()` and `bool(zip)` style checks
     (D4 reversed: the operator stays for C++23 parity).

3. Introduce Catch2 tags:
   - `[constraints]` for SFINAE / availability tests.
   - `[proxy]` for proxy-reference and `vector<bool>` tests.
   - `[input]` for input-range tests.
   - `[extension]` for any intentionally retained non-standard behavior.
     (After this plan, the extensions are: support for classic
     `std::sort` via proxy reference; `front()`/`empty()` on input-only
     zips (std `view_interface` requires forward / sized-or-forward);
     the clipped O(1) `end()` for random-access common-but-unsized
     ranges (std requires sized). `operator bool()` stays and is NOT an
     extension.)

4. Grep after edits and ensure these patterns return ZERO matches:
   - `zip\[` where the surrounding context mentions `std::list` or
     `std::forward_list`.
   - `\.size\(\)` near `forward_list` in tests.
   - `\.back\(\)` where any zipped component is `std::list` or
     `std::forward_list` (or any other non-random-access / non-common
     range) in tests.

### Validation

- `[VBASE]`.
- Run `[temporaries]`, `[iterator_category]`, `[algorithms]` filters.

---

## Task 2: C++11 smoke target

- [x] Priority: P0
- [x] Area: new `tests/cxx11_smoke.cpp`, `tests/CMakeLists.txt` (or new
  `cxx11_smoke/CMakeLists.txt`)
- [x] Preconditions: none

### Description

The public header must compile and behave correctly in pure C++11.
Currently only the example target tests this, which covers a narrow
surface. The smoke target also detects the `static constexpr auto INDICES`
ODR-use risk and the missing `<initializer_list>` include.

### Steps

1. Create `tests/cxx11_smoke.cpp` whose VERY FIRST `#include` is
   `#include "zip_view.hpp"`. No other header may precede it. This proves
   Task 3's self-containment fix.

2. Add a CMake target `ZipViewCxx11Smoke`:

   ```cmake
   add_executable(ZipViewCxx11Smoke tests/cxx11_smoke.cpp)
   target_include_directories(ZipViewCxx11Smoke PRIVATE
     ${CMAKE_SOURCE_DIR}/include)
   set_target_properties(ZipViewCxx11Smoke PROPERTIES
     CXX_STANDARD 11
     CXX_STANDARD_REQUIRED ON
     CXX_EXTENSIONS OFF)
   add_test(NAME ZipViewCxx11Smoke COMMAND ZipViewCxx11Smoke)
   ```

3. Do NOT link Catch2 into this target. Use `<cassert>` for runtime
   checks. The point is to exercise the header in C++11 mode, not to run
   Catch2.

4. Cover these code paths, each in a separate `static void smoke_*()`
   helper called from `main()`:
   - lvalue zip over `std::vector<int>`.
   - lvalue zip over `std::list<int>`.
   - lvalue zip over `std::deque<int>` and `std::vector<int>` mixed.
   - temporary zip: `auto z = gst::ranges::views::zip(std::vector<int>{1,2},
     std::vector<int>{3,4});`.
   - const-qualified zip over lvalue containers.
   - nested zip of two zip views.
   - iterator `++`, `*`, `==`, `!=`, range-based `for`.
   - `front()` for vector and list zips.
   - `back()` ONLY on all-random-access common zips (vector, deque,
     array). Do NOT call `back()` on list or forward_list zips (D6).
   - `operator[]` ONLY on all-random-access zips.
   - assigning through a tuple of references: `std::get<0>(*z.begin()) = 7;`
     followed by assertion that the underlying container changed. (This
     keeps working after Task 18 because `zip_reference` inherits from
     `std::tuple`.)
   - empty zip via `gst::ranges::views::zip()` is NOT covered here; it is
     added to this smoke target by Task 8 (adding it now would break the
     build until Task 8 lands).

5. `INDICES` ODR audit (sub-step, executed as part of this task):
   - If the C++11 smoke build link step fails with "undefined reference"
     to `zip_view<...>::INDICES`, do ONE of:
     - **Preferred**: delete the `static constexpr auto INDICES` member
       in `include/zip_view.hpp` and replace every use of `INDICES` with
       a local `detail::make_index_sequence<sizeof...(Containers)>{}` (for
       `zip_view` members) or
       `detail::make_index_sequence<std::tuple_size<IterTuple>::value>{}`
       (for `basic_iterator` members).
     - Alternative: add an out-of-class definition
       `template <typename... Cs> constexpr auto zip_view<Cs...>::INDICES;`.
       This is wordier and easier to break later. Prefer deletion.
   - Record in the commit message which option was taken.

### Validation

- `cmake --build build --target ZipViewCxx11Smoke --parallel`.
- `ctest --test-dir build -R Cxx11Smoke --output-on-failure`.

---

## Task 3: Make the header self-contained

- [x] Priority: P0
- [x] Area: `include/zip_view.hpp`
- [x] Preconditions: Task 2 (to verify)

### Description

The header uses `std::initializer_list<int>` for pack expansion in
several places (currently at lines 281, 287, 293, 457) but does not
include `<initializer_list>`. It works only through transitive includes
from `<algorithm>` or `<tuple>` and that is implementation-defined.

### Steps

1. Add `#include <initializer_list>` to the standard-includes block.
2. After Task 18 lands, re-check whether `<functional>` is needed (only
   if the proxy reference uses `std::reference_wrapper`). Do not add it
   speculatively in this task.

### Validation

- Task 2 smoke build succeeds with `zip_view.hpp` as the first include.
- `[VBASE]`.

---

## Task 4: Remove dishonest `constexpr` and unconditional `noexcept`

- [x] Priority: P0
- [x] Area: `include/zip_view.hpp`
- [x] Preconditions: none

### Description

The current code marks `size()` as `constexpr` (line 499) but `size()`
calls `min_size()` which calls `std::distance` on non-random-access
iterators — not `constexpr` in C++11. Several functions are marked
`noexcept` even though they invoke user iterator operations that may
throw: `iter_swap` (line 446), `operator==`/`!=` (348–355),
`operator bool` (485), `empty()` (500).

### Steps

1. Remove `constexpr` from `zip_view::size()`.
2. Remove `constexpr` from `zip_view::empty()` (line 500) as well: it
   calls `size()`, which is no longer `constexpr` after step 1, so
   keeping `constexpr` on `empty()` is ill-formed.
3. Remove unconditional `noexcept` from each of:
   - friend `iter_swap(basic_iterator, basic_iterator)`.
   - `basic_iterator::operator==`.
   - `basic_iterator::operator!=`.
   - `zip_view::operator bool()` (the function itself STAYS per reversed
     D4, but its `noexcept` is dishonest because `empty()` may throw for
     user iterators).
   - `zip_view::empty()`.
   - Any random-access relational operator on `basic_iterator` currently
     marked `noexcept` that relies on user-supplied `operator<`.
4. Do NOT re-add conditional `noexcept` in this task. Re-adding it is
   deferred to Task 32 and only if free (i.e., simple traits suffice).

### Validation

- Add a `tests/iter.cpp` static check using a custom iterator with
  throwing swap. Bind the iterators before the check, then assert
  `STATIC_REQUIRE(!noexcept(iter_swap(a, a)))` and
  `STATIC_REQUIRE(!noexcept(a == a))`. Do not call `begin()`/`end()` inside
  the `noexcept` operand: those calls have no `noexcept`, so they hide the
  tested operator's specifier.
- `[VBASE]`.

---

## Task 5: C++11 detection traits and category helpers

- [x] Priority: P0
- [x] Area: `include/zip_view.hpp` namespace `gst::detail`,
  new `tests/traits.cpp`
- [x] Preconditions: none

### Description

Extend, do not duplicate, the existing helpers (lines 40–93 in current
code): `index_sequence`, `make_index_sequence`, `is_at_least_category`,
`is_at_least_bidirectional`, `is_at_least_random_access`,
`zip_iterator_category_impl`, `zip_iterator_category`.

### Steps

1. Add `void_t`:

   ```cpp
   template <typename...> struct make_void { using type = void; };
   template <typename... Ts> using void_t = typename make_void<Ts...>::type;
   ```

2. Add boolean-pack helper for "all true":

   ```cpp
   template <bool...> struct bool_pack {};
   template <bool... Bs>
   struct all_true : std::is_same<bool_pack<true, Bs...>,
                                  bool_pack<Bs..., true>> {};
   ```

3. Add detection traits using `void_t`:
   - `has_begin_end<T>` — detects `std::begin(std::declval<T&>())` and
     `std::end(std::declval<T&>())` are valid.
   - `has_const_begin_end<T>` — same but with `T const&`.
   - `has_member_size<T>` — detects `std::declval<T const&>().size()` is
     valid.
   - `is_c_array<T>` — true for `T[N]`.
   - `is_view_storable<T>` — true if `T` is an lvalue reference whose
     referent satisfies `has_begin_end`, OR `T` is an rvalue whose
     decayed type satisfies `has_begin_end` AND is move-constructible.
     This becomes the constraint for `views::zip` in Task 7.

4. Add category-level predicates (add `is_at_least_input` and
   `is_at_least_forward`; the file already has bidir and RA):
   ```cpp
   template <typename C>
   struct is_at_least_input
     : is_at_least_category<C, std::input_iterator_tag> {};
   template <typename C>
   struct is_at_least_forward
     : is_at_least_category<C, std::forward_iterator_tag> {};
   ```

5. **Extend the category metafunction to a four-way conditional.**
   Replace the existing `zip_iterator_category_impl<Iter, Rest...>` body
   with one that returns:
   - `random_access_iterator_tag` if all components are RA.
   - else `bidirectional_iterator_tag` if all are bidir.
   - else `forward_iterator_tag` if all are forward.
   - else `input_iterator_tag`.

   Keep the alias `zip_iterator_category<Iters...>`. Do NOT add a
   separate `..._from_tuple` helper; Task 6 will feed the existing alias
   with `tuple_element_t<Is, IterTuple>...`.

6. Add `range_size(T const&)` overload set returning `std::size_t`:
   - For C arrays — `extent` value.
   - For types satisfying `has_member_size` — `t.size()`.
   - SFINAE-disabled otherwise.

7. Add `is_sized_view<View>`:
   - true if the view's underlying container satisfies
     `has_member_size` or `is_c_array`.
   - false otherwise.
   - This is what Task 13's `zip_view::size()` SFINAE will check.

8. Add `is_common_range<View>` — true if `decltype(begin(v))` is the
   same type as `decltype(end(v))`. (All current STL containers are
   common. Custom sentinel ranges may not be.) This feeds Task 6's
   strategy selector and Task 14's `back()` constraint.

9. Add `is_swappable_iter<Iter>`:

   Detect `*std::declval<Iter&>()` first, then detect an ADL-enabled
   `swap` on that dereferenced type. Do not put `std::iter_swap` in the
   SFINAE operand: on libc++ its exception specification instantiates an
   invalid `swap` expression and causes a hard error, while on libstdc++
   in C++11 it is unconstrained and always evaluates to true.

   ```cpp
   namespace swap_detail
   {
   using std::swap;

   template <typename T>
   auto is_swappable_test(int)
     -> decltype(swap(std::declval<T>(), std::declval<T>()), std::true_type{});
   template <typename T>
   auto is_swappable_test(long) -> std::false_type;

   template <typename T>
   struct is_swappable : decltype(is_swappable_test<T>(0)) {};
   } // namespace swap_detail

   template <typename, typename = void>
   struct is_swappable_iter : std::false_type {};
   template <typename I>
   struct is_swappable_iter<I, void_t<decltype(*std::declval<I&>())>>
     : swap_detail::is_swappable<decltype(*std::declval<I&>())> {};
   ```

   Note: `std::ranges::iter_swap` is C++20+; do not reference it from
   the header.

10. C++11 hygiene rules for this file:
    - No `std::index_sequence`, `std::void_t`, `std::conjunction`,
      `if constexpr`, `auto` return type deduction in non-trailing
      position, generic lambdas, or variable templates.
    - All `using` alias templates are allowed (C++11).
    - All `static_assert(condition, "msg")` are allowed.

### Validation

- New `tests/traits.cpp` with `STATIC_REQUIRE`:
  - `has_begin_end<std::vector<int>>::value` is true.
  - `has_begin_end<int>::value` is false.
  - `is_sized_view<ref_view<std::list<int>>>::value` is true.
  - `is_sized_view<ref_view<std::forward_list<int>>>::value` is false.
  - `is_at_least_input<std::input_iterator_tag>::value` is true.
  - `is_at_least_forward<std::input_iterator_tag>::value` is false.
  - `is_swappable_iter<int*>::value` is true;
    `is_swappable_iter<std::vector<int>::const_iterator>::value` and a
    custom non-swappable iterator are false.
  - A `void_t` detection probe confirms `range_size` is disabled for
    `std::forward_list<int>`.
- Tag tests with `[traits]`.
- C++11 smoke target still builds.
- `[VBASE]`.

### Completion

- Validation: `[VBASE]` passed; `[traits]` 59 assertions in 8 cases;
  ZipViewExamples and ZipViewCxx11Smoke built; smoke exited 0.
- Gates: C++ APPROVED (round 2; round 1 blocker fixed by ADL-swap
  detection), Clean Code APPROVED, QA APPROVED.
- Accepted notes (non-blocking): add distinguishing tests for
  `has_const_begin_end`, ADL-only swap, and non-movable rvalue;
  `TEST_CASE` instead of `SCENARIO` in `tests/traits.cpp`; add rationale
  comment to `swap_detail`; factor repeated `is_sized_view` expression;
  include `<utility>` directly in `tests/traits.cpp`.
- Advisory: laudse unavailable (subagent usage limit).

---

## Task 6: Iterator core rewrite — strategy split, category, value/reference, iter_swap, iter_move, end-handling

- [x] Priority: P0
- [x] Area: `include/zip_view.hpp` (the `basic_iterator` block,
  `min_size`, `begin_impl`, `end_impl`, `subscripts`)
- [x] Preconditions: Tasks 4, 5

### Description

This task replaces what were Tasks 8, 9, 10, 11, and 12 in the original
plan. Those parts of the code are tightly coupled and must be changed
together to avoid an inconsistent intermediate state. This is the
highest-risk task in the plan. Take it as one commit (or one PR) and run
all validation steps before merging.

The fixes covered here:

- A. End-handling no longer calls `std::distance` for non-RA ranges.
  Tag-dispatched strategy: RA + common uses the cheap pre-clipped end
  (current behavior, kept). Everything else uses a sentinel-style
  iterator carrying both `cur_` and `end_` tuples plus an `is_end_` flag.
- B. Iterator category computed from `IterTuple`, not from
  `iter_t<Containers>...`. Input iterators now produce
  `input_iterator_tag`.
- C. `value_type` computed from `iterator_traits<Iter>::value_type` per
  component (correct for proxy iterators like `vector<bool>` and for
  const iterators). `reference` is the tuple of actual deref-expression
  types (NOT lvalue-reduced). `pointer = void`. Note: Task 18 will
  switch `reference` to a proxy reference type for classic `std::sort`
  support; this task lays the structure, Task 18 swaps the type.
- D. `iter_swap` uses unqualified `iter_swap(get<Is>(a), get<Is>(b))`
  with `using std::iter_swap;` so ADL is found.
- E. `iter_move` is added as a hidden friend with return type
  `std::tuple<iter_rvalue_reference_t<I>...>` (i.e. tuple of T&&).

### Steps

#### 6.1 Strategy selector

Add a compile-time predicate in `gst::detail`:

```cpp
template <typename... Views>
struct zip_use_cheap_end {
  // True iff every view's iterator is random-access AND every view is
  // a common range. Uses traits from Task 5.
  static constexpr bool value =
    all_true<is_at_least_random_access<
               typename std::iterator_traits<
                 decltype(std::begin(std::declval<Views&>()))>::iterator_category>::value...>::value
    && all_true<is_common_range<Views>::value...>::value;
};
```

(C++11 caveat: `all_true` is the helper added in Task 5. The above is
illustrative; the actual implementation may need an intermediate alias
because nested `::iterator_category` inside a pack-expanded
`std::iterator_traits` is fine in C++11 but takes care.)

Define two iterator implementations behind one user-visible type by
deriving from a base or by selecting a member via
`std::conditional`. Recommended approach: a single `basic_iterator`
template parameterized by `IterTuple` and `bool Cheap`, with two
specializations of an internal `end_state<IterTuple, Cheap>` member.

The predicate must be evaluated per instantiation on the possibly-const
view types: const `begin()`/`end()` select the strategy from
`const Views&` iterators, mutable `begin()`/`end()` from `Views&`. A
custom range with random-access mutable iterators but forward-only const
iterators (see the constness validation test below) must take the cheap
path when mutable and the sentinel path when const.

#### 6.2 Cheap path (RA + common)

- Stores only `IterTuple cur_`.
- `begin_impl(seq)` and `end_impl(seq)` keep their current shape:
  - `begin_impl` returns the tuple of begins.
  - `end_impl` computes the minimum length as
    `std::min({(end_i - begin_i)...})` using iterator subtraction —
    O(1) per range for random-access iterators, never `std::distance`,
    and works for C arrays and custom random-access ranges that have no
    `.size()` member — then pre-clips each begin with `+=`.
- Equality is tuple equality of `cur_`.
- `operator-(other)` returns `std::get<0>(cur_) - std::get<0>(other.cur_)`;
  valid because pre-clipped means components are aligned.
- `operator<`, `<=`, `>`, `>=` use the first component, same justification.

#### 6.3 Sentinel path (everything else)

- Stores `IterTuple cur_`, `IterTuple end_`, `bool is_end_`.
- `begin_impl(seq)` returns a non-end iterator with `cur_` set to the
  begin tuple and `end_` set to the end tuple, `is_end_ = false`.
- `end_impl(seq)` returns an end iterator. It does NOT call
  `std::distance`. It sets `cur_` to the end tuple, `end_` to the end
  tuple, and `is_end_ = true`. (The `cur_` value is unused for an end
  iterator; setting it to the end tuple keeps the type non-throwing.)
- Equality rules (spell these out in code comments so readers don't have
  to re-derive them):
  - Two non-end iterators compare equal iff their `cur_` tuples are
    equal componentwise. Used inside Catch tests and inside
    `operator-` when present.
  - A non-end vs an end iterator compares equal iff ANY component of
    `cur_` equals its corresponding stored `end_` entry. This is the
    "stop at shortest range" rule from C++23.
  - Two end iterators compare equal.
- Increment: advance every component by 1 unconditionally. After
  increment the iterator may have ANY component equal to its end —
  the comparison rule above handles termination.
- Decrement (only enabled if all components are bidirectional, see
  Task 11): decrement every component by 1. Precondition: the iterator
  is NOT an end iterator (`is_end_ == false`). Decrementing an end
  iterator is forbidden in this path: the stored end tuple holds each
  component's own end, so `--end()` would yield per-component
  `end_i - 1`, which is NOT the lockstep-last element for unequal-length
  ranges (e.g. `zip(vector{1,2,3}, list{'a','b'})` would give `(3,'b')`
  instead of `(2,'b')`). `back()` therefore cannot use `--end()` here
  and is restricted to the cheap path (Task 14, D6).
- The sentinel path provides NO `operator-` at all. (A previous draft
  of this plan enabled it "when every component is random-access and
  common", but a zip with all random-access common components takes the
  cheap path by definition, so that condition can never hold here.)
  Document this in a comment.

#### 6.4 Category

- Replace `using iter_category = zip_iterator_category<iter_t<Containers>...>`
  with
  `using iter_category = zip_iterator_category<
    typename std::tuple_element<Is, IterTuple>::type...>`
  computed inside a small alias helper that unpacks `IterTuple`. The
  existing `zip_iterator_category` from Task 5 accepts an iterator pack.
- `iterator_category` member alias mirrors `iter_category`.
- Const-iterator instantiation now picks up const iterator categories
  correctly, since `IterTuple` IS `iterators_const` for the const case.

#### 6.5 value_type, reference, pointer

- `value_type`: tuple of `std::iterator_traits<Iter>::value_type` for
  each component iterator drawn from `IterTuple`. This is the only
  correct choice for proxy iterators and const iterators.
- `reference`: tuple of actual `decltype(*it)` per component drawn from
  `IterTuple`. Keep this as a tuple type until Task 18 introduces the
  proxy reference. Note: for `vector<bool>::iterator`, this is
  `std::tuple<std::vector<bool>::reference>` (the proxy bit reference).
- `pointer`: `void`. `operator->` is NOT provided. This breaks the
  classic-iterator promise; Task 18 restores classic `std::sort` via a
  proxy reference type that supports assignment from rvalues.
- `difference_type`: `std::ptrdiff_t`. (Computing
  `std::common_type` over heterogeneous component difference types is
  deferred; not needed for any STL container.)

#### 6.6 iter_swap

- Replace the implementation at line 458 (current
  `std::swap(*get<Is>(lhs), *get<Is>(rhs))`) with:

  ```cpp
  using std::iter_swap;
  // expand via initializer_list<int> as elsewhere in the file:
  static_cast<void>(std::initializer_list<int>{
    (iter_swap(std::get<Is>(lhs.cur_), std::get<Is>(rhs.cur_)), 0)...});
  ```

- Remove the unconditional `noexcept`. Do not add conditional `noexcept`
  in this task.
- Keep `iter_swap` as a hidden friend on `basic_iterator` so ADL finds
  it from `zip_view`'s iterator type.
- SFINAE-enable on `all_true<is_swappable_iter<Iter>::value...>`. This
  makes `iter_swap` unavailable for zips whose components are not
  swappable, instead of failing deep in a template body.

#### 6.7 iter_move

Add a hidden friend on `basic_iterator`:

```cpp
template <std::size_t... Is>
static auto iter_move_impl(basic_iterator const& it,
                           detail::index_sequence<Is...>)
  -> std::tuple<decltype(std::move(*std::get<Is>(it.cur_)))...>
{
  return std::tuple<decltype(std::move(*std::get<Is>(it.cur_)))...>(
    std::move(*std::get<Is>(it.cur_))...);
}

friend auto iter_move(basic_iterator const& it)
  -> decltype(iter_move_impl(it, INDICES_OR_LOCAL))
{
  return iter_move_impl(it, INDICES_OR_LOCAL);
}
```

Important pitfalls a simpler agent must NOT step in:

- Return type is `tuple<decltype(std::move(*it))...>` = tuple of T&&. It
  is NOT `tuple<value_type...>`. Returning by value materializes moves
  too early and breaks move-only semantics.
- Use unqualified `iter_move(component)` with `using std::iter_move;` if
  C++20 `std::ranges::iter_move` is needed for components. In C++11
  this is not available; the `std::move(*it)` fallback is correct for
  all STL iterators and our supported custom iterators.
- Do not mark `noexcept` unconditionally. Skip `noexcept` for this task.

#### 6.8 Replace and remove old code

- Delete `min_size()` from `zip_view` (line 213 in current code). Move
  its logic into the cheap-path `end_impl` only, and re-implement it
  using sized-range traits from Task 5 — no `std::distance`.
- Delete the old `subscripts()` helper (line 246) — Task 12 reimplements
  `operator[]` as `*(begin() + idx)`.
- Update `begin()`, `end()`, const versions to return the new iterator
  type with the right strategy for their instantiation (const vs
  mutable, see 6.1).
- Remove the misleading performance comment block (lines 172–177) and
  replace with: "end() is O(1) for random-access common ranges. For
  other ranges, end() returns a sentinel-style iterator that does not
  traverse the input."

### Validation

- `[VBASE]` passes.
- `[iterator_category]` tests pass, including new input-tag test (add
  one if missing).
- `[algorithms]` tests pass (ranges::sort, ranges::copy, etc.).
- `[temporaries]` tests pass.
- Add an instrumented forward range whose `iterator::operator++` bumps
  a counter; assert that `end()` does NOT increment any of these
  counters.
- Add a move-only test using `std::vector<std::unique_ptr<int>>` for
  both source and destination, exercising `std::ranges::move`. Assert
  source pointers are null and destinations hold the moved values.
- Add an `iter_swap` ADL test: a custom iterator type whose ADL
  `iter_swap` bumps a counter; assert the counter increments through
  `std::ranges::swap_ranges` on a zip.
- Add a constness test: a custom range with random-access mutable
  iterator and forward-only const iterator. Assert that
  `decltype(z)::const_iterator::iterator_category` is
  `std::forward_iterator_tag`.
- Pre-step (before touching code): capture the benchmark baseline on the
  pre-Task-6 commit: configure Release with benchmarks enabled, build,
  run `./build-release/benchmarks/ZipViewBenchmark`, and save the
  output. Without this, the 10% gate below is unmeasurable.
- Benchmark gate: before merging, run
  `./build-release/benchmarks/ZipViewBenchmark` against a baseline
  measured on the pre-Task-6 commit. Cheap path benchmarks
  (vector+vector zips) must not regress by more than 10%. If they do,
  inspect: most likely cause is missed `is_common_range` detection
  forcing the sentinel path.

### Completion

- Validation: Debug `ZipViewTests`, `ZipViewExamples`, and
  `ZipViewCxx11Smoke` built; `ctest` 2/2 passed; full suite 712
  assertions in 119 cases; focused `[iterator]` 65/10,
  `[iterator_category]` 9/3, `[algorithms]` 204/47,
  `[algorithms][move]` 16/2, `[algorithms][swap]` 9/2,
  `[iterator][back]` 10/2, `[temporaries]` 21/8; strict C++11
  clang/g++ checks clean; strict Clang 23 `-Weverything` clean without
  `-Wno-unsafe-buffer-usage`; formatting/diff checks clean;
  ASan/UBSan proxy and back probes clean; QA independent probes match
  `std::ranges::zip`; vector+array benchmark gate passed (after5 ratios
  0.940-1.073; QA clean-snapshot rounds all within 10%).
- Gates: laudse advisory `Minimal. Ship.` after safe alias
  simplification; cpp-reviewer round 1 `CHANGES_REQUESTED` (sentinel
  `back()` used forbidden `--end()`; `iter_move` returned dangling
  references for proxy/prvalue dereference) fixed, round 2 `APPROVED`;
  clean-code-reviewer `APPROVED` with accepted Medium/Low notes;
  qa-engineer `APPROVED` with non-blocking notes.
- Accepted notes (non-blocking): Clean Code Medium/Low notes (add why
  comment on `zip_iter_move_element` lvalue T&& vs proxy-by-value rule;
  distinguish tuple-vs-pack helper names; readability aliases for
  `zip_use_cheap_end`; replace plan-artifact comment references; trim
  duplicated operator rationale; align `declval<Iter&>` vs
  `Iter const&`; dedupe `end_impl` true-overload min-length expression;
  optional `back()` helper dedupe; comment `any_equal`; test style
  cleanups for vector<bool> init, bool static_assert, postfix `++`,
  probe-iterator comments/names, advance-test comment, optional
  post-equality increment assertion); C++ residual notes (sentinel
  random-access ops other than `operator-` and end-type assumption are
  documented and intentionally left to Tasks 9, 11, 12, 14); QA notes
  (nested-iota cheap-path benchmark codegen volatility outside the
  vector+array gate shows mixed faster/slower results and a moved std
  control; sentinel `--` precondition still permits e.g. `std::reverse`
  on unequal sentinel zips, accepted by D6/Task 6.3 and worth README
  wording; `zip_iter_move_element` returns decayed value for non-lvalue
  T&& dereference like `move_iterator`, matching plan rule but not
  C++23 `iter_rvalue_reference_t`; mutable-only range const iteration
  remains deferred to Task 17).
- Advisory: laudse round 1 `Simplify: end_state is_end_ + equals →
  single any-component equality`; applied only the safe tag-alias
  simplification; retained plan-mandated `is_end_` (D5/Task 6.3),
  Task 5 traits (needed by Tasks 7-9 and `tests/traits.cpp`), and
  `is_swappable_iter` (Task 6.6); sentinel `--end()` precondition is
  tracked by D6/Task 11.

---

## Task 7: Constrain `views::zip` to range-like arguments

- [x] Priority: P0
- [x] Area: `include/zip_view.hpp` (the `views::zip` overload and
  `zip_view` constructor)
- [x] Preconditions: Task 5 (`is_view_storable`), Task 6 (iterator core
  stable)

### Description

`views::zip` currently accepts any pack and fails deep in template
instantiation for non-ranges. C++23 constrains it to viewable ranges.

### Steps

1. SFINAE-enable the variadic `views::zip(Containers&&...)` overload
   only when `all_true<detail::is_view_storable<Containers>::value...>::value`.
2. `is_view_storable<T>` (from Task 5) already covers the
   lvalue-vs-rvalue policy: lvalue ranges need begin/end; rvalues
   additionally need move-constructibility of the decayed type.
3. `zip_view`'s constructor takes the same constraint at the type-pack
   level so that direct construction is constrained too.
4. Do NOT use `static_assert` inside the function body — SFINAE removal
   is correct so that `views::zip(int)` simply does not match this
   overload and yields a clearer error message.

### Validation

- New tests in `tests/constraints.cpp` (or `tests/edge.cpp`):
  - Define `template <typename, typename = void> struct can_zip
    : std::false_type {};` and a specialization detecting valid call.
  - `STATIC_REQUIRE(can_zip<std::vector<int>&>::value)`.
  - `STATIC_REQUIRE(!can_zip<int>::value)`.
  - `STATIC_REQUIRE(can_zip<std::vector<int>>::value)` (rvalue).
- `[VBASE]`.
- C++11 smoke target.

### Completion

- Validation: Debug reconfigure/build of `ZipViewTests`,
  `ZipViewExamples`, and `ZipViewCxx11Smoke` is clean; `ctest` passes
  2/2; focused `[constraints]` passes 3 assertions in 1 test case; full
  suite passes 715 assertions in 120 test cases; C++11 smoke exits 0;
  strict Clang 23 `-Weverything` passes on `tests/constraints.cpp`
  without `-Wno-unsafe-buffer-usage`; changed lines are clang-format
  clean and `git diff --check` is clean; QA out-of-tree `qa_phase7.cpp`
  verified accepted/rejected SFINAE cases and runtime behavior.
- Gates: laudse advisory `Minimal. Ship.`; cpp-reviewer `APPROVED`
  (minor/nit accepted notes); clean-code-reviewer `APPROVED` (Low
  notes); qa-engineer `APPROVED` (non-blocking notes).
- Accepted notes (non-blocking): constructor-level and lvalue-non-range
  regression tests are a follow-up (three required cases are covered);
  the duplicate `all_true<is_view_storable<...>>` constraint could use
  an optional helper if a third site appears; mismatched explicit
  class-template arguments remain a pre-existing hard error;
  `std::void_t` is acceptable in C++23 tests; const rvalue ranges are a
  pre-existing limitation; mutable-only rvalue ranges are tracked by
  Task 17; zero-argument `views::zip()` is tracked by Task 8.
- Advisory: laudse reported net -0 lines possible; both
  `is_view_storable` and `all_true` pre-exist and are only wired into
  the two enable_ifs; template reflow is harmless.

---

## Task 8: Zero-argument `views::zip()` support

- [x] Priority: P0
- [x] Area: `include/zip_view.hpp`
- [x] Preconditions: Task 6

### Description

C++23 `views::zip()` is expression-equivalent to
`auto(std::views::empty<std::tuple<>>)` (verified against cppreference
and libc++). The `empty_zip_view` type below is a semantic equivalent:
always empty, `size() == 0`, `begin() == end()`. (The std return type's
iterators are raw `std::tuple<>*` pointers; ours is a small bespoke
iterator. The observable difference is limited to the iterator's exact
type and is documented in the README.) The current implementation
cannot instantiate a zero-component `zip_view` correctly because
`std::min({})` in `min_size` is ill-formed and the iterator type
templates assume at least one component.

### Steps

1. Add a dedicated `empty_zip_view` type in
   `gst::ranges::detail::empty_zip` (or directly in `gst::ranges` if
   exposing as the return type is simpler):
   - `value_type = std::tuple<>`.
   - `reference = std::tuple<>`.
   - Nested `iterator` type with:
     - `using iterator_category = std::random_access_iterator_tag;`
     - `using value_type = std::tuple<>;`
     - `using reference = std::tuple<>;`
     - `using pointer = void;`
     - `using difference_type = std::ptrdiff_t;`
     - default constructor; copy/move ctors and assignment defaulted.
     - `operator++` (++/post), `operator--`, `operator+=`, etc. as
       no-ops returning `*this`.
     - `operator*` returns `std::tuple<>{}`.
     - `operator==`, `!=` always return `true` / `false` respectively
       across any two iterators of this type (since the view is always
       empty, begin == end).
   - `begin()`, `end()`: both return `iterator{}`. Equal by construction.
   - `size()` returns `0`.
   - `empty()` returns `true`.
   - `explicit operator bool()` returning `false` (D4: kept for parity,
     as on the main `zip_view`).
2. Add a non-template `inline` overload `views::zip()` returning
   `empty_zip_view`, declared BEFORE the variadic overload.
3. Do not attempt to make `zip_view<>` itself work — the dedicated type
   is simpler and avoids edge cases in every helper added in Tasks 5–6.
4. Add the empty-zip coverage to the C++11 smoke target from Task 2:
   `auto z = gst::ranges::views::zip();` with `assert(z.empty());`,
   `assert(z.size() == 0);`, `assert(z.begin() == z.end());`. (Deferred
   from Task 2 to keep the smoke target buildable between tasks.)

### Validation

- Tests in `tests/empty.cpp` (new) or `tests/edge.cpp`:
  - `auto z = gst::ranges::views::zip();`
  - `REQUIRE(z.empty());`
  - `REQUIRE(z.size() == 0);`
  - `REQUIRE(z.begin() == z.end());`
  - When compiling C++23 tests, compare with
    `std::ranges::views::zip()` semantically.
- Smoke target.
- `[VBASE]`.

### Completion

- Validation: Debug `cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug` configure and
  build of `ZipViewTests`, `ZipViewExamples`, and `ZipViewCxx11Smoke` clean;
  `ctest --test-dir build --output-on-failure` 2/2 passed; C++11 smoke exits 0;
  focused `[empty]` 33 assertions in 1 test case; full suite 748 assertions in
  121 test cases; strict C++11 `clang++`/`g++` syntax checks on
  `tests/cxx11_smoke.cpp` clean; strict Clang 23 `-Weverything` on
  `tests/empty.cpp` without `-Wno-unsafe-buffer-usage` clean; changed lines
  clang-format clean and `git diff --check` clean; QA probes verified
  `std::ranges` parity, iterator concepts, trivial special members, nested
  zero-argument zips, and clear `views::zip<>()` overload failure.
- Gates: laudse advisory `Minimal. Ship.` after removing redundant explicit
  `= default` special members; cpp-reviewer round 1 approved with minor
  hardening (zero-argument overload constraint, concept assertions, README
  wording) applied, round 2 `APPROVED` with no findings; clean-code-reviewer
  `APPROVED` with accepted Low notes; qa-engineer `APPROVED` with non-blocking
  notes.
- Accepted notes (non-blocking): Clean Code Low notes — add a rationale comment
  above the always-equal relational operators, consider extra `STATIC_REQUIRE`
  signature checks alongside tautological runtime no-op assertions, remove the
  duplicate `REQUIRE(it == z.end())`, and optionally add a negative detection
  test for `views::zip<>()`. QA non-blocking notes — extend semantic parity
  checks (`std::ranges::equal/distance/size/empty/copy`), static checks for
  return types/trivial special members/negative `zip<>()`, Clang 23-only
  `-Wlifetime-safety-intra-tu-suggestions` on header `operator++`/`operator--`
  when templates are instantiated (pre-existing warning family, not emitted by
  CI Clang), README could note `empty_zip_view` is not a full C++23 `view`,
  and `views::zip()` could optionally be `noexcept`.
- Advisory: laudse round 1 `Simplify` removed the five redundant explicit
  `= default` iterator special members (implicit defaults remain trivial);
  relational operators were kept because they make the random-access iterator
  category honest and match Task 8 validation. Re-review reported net
  `-0 lines possible`.

---

## Task 9: Constrain `zip_view::size()` to all-sized component views and reimplement `empty()` without it

- [x] Priority: P0
- [x] Area: `include/zip_view.hpp` (the views and `zip_view`)
- [x] Preconditions: Task 5, Task 6

(Merged with former Task 10: `empty()` currently calls `size()`, so
constraining `size()` without simultaneously reimplementing `empty()`
leaves a broken intermediate build for zips containing non-sized
ranges. Both changes land in the same commit.)

### Description

C++23 `zip_view::size()` exists only when all underlying ranges are
sized. The current implementation exposes traversal-based `size()` for
all ranges via `min_size()`.

### Steps

1. Add `.size()` passthrough on `detail::ref_view<C>` and
   `detail::owning_view<C>` when the underlying container has `.size()`.
   Implement as a SFINAE'd overload:

   ```cpp
   template <typename U = Container>
   auto size() const
     -> typename std::enable_if<detail::has_member_size<U>::value,
                                std::size_t>::type
   { return container_->size(); }
   ```

   For C arrays, add a `ref_view<C[N]>` overload returning
   `std::extent<C[N]>::value`. Note: arrays never reach `owning_view`
   (`std::decay` turns them into pointers, and Task 7's
   `is_view_storable` rejects rvalue arrays), so the array overload
   belongs on `ref_view` only.
2. SFINAE-enable `zip_view::size() const`:

   ```cpp
   template <typename V = storage_tuple,
             typename std::enable_if<
               detail::all_views_sized<V>::value, int>::type = 0>
   auto size() const -> std::size_t;
   ```

   `all_views_sized` is the conjunction of `is_sized_view` over all
   storage tuple components.
3. Implementation of `size()`: take `min` over `range_size(get<Is>(views_))`.
   No `std::distance`. No iterator traversal.
4. Remove the old `min_size()` member entirely. Task 6 already inlined
   what the cheap path needs. (Only the const `size()` overload exists
   today, at line 499; there is no non-const overload to remove.)
5. Reimplement `empty()` in the same commit (merged Task 10). Zip
   emptiness is: any component is empty.

   ```cpp
   template <std::size_t... Is>
   auto empty_impl(detail::index_sequence<Is...>) const -> bool
   {
     bool any_empty = false;
     static_cast<void>(std::initializer_list<int>{
       (any_empty = any_empty ||
                    (std::get<Is>(views_).begin() == std::get<Is>(views_).end()),
        0)...});
     return any_empty;
   }
   auto empty() const -> bool { return empty_impl(INDICES_OR_LOCAL); }
   ```

   C++11 lacks fold expressions; the `initializer_list` pattern
   short-circuits semantically inside the helper but evaluates all
   members. For STL containers this is cheap. If short-circuit really
   matters, replace with a recursive helper — not required.
6. No `noexcept` on `empty()` unless trivially derivable from
   `is_nothrow_*` traits (skip in this task).
7. `empty()` works on const and non-const views identically.

### Validation

- Positive: `STATIC_REQUIRE(detail::has_size<zip_view<...>>::value)`
  for vector+array, vector+vector, vector+deque, vector+list,
  vector+C-array.
- Negative: same predicate is `false` for any zip containing
  `forward_list`.
- Runtime: `gst::views::zip(v, lst).size()` returns the smaller of the
  two lengths.
- `empty()`: existing emptiness tests pass.
- `empty()`: add an instrumented forward range whose `operator++`
  increments a counter. Construct a zip containing it. Assert
  `z.empty()` does NOT increment the counter.
- `[VBASE]`.

### Completion

- Validation: Debug `cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug` configure and
  build of `ZipViewTests`, `ZipViewExamples`, and `ZipViewCxx11Smoke` clean;
  `ctest --test-dir build --output-on-failure` 2/2 passed; C++11 smoke exits 0;
  focused `[size]` 9 assertions in 2 test cases; `[iterator]` 67 assertions in
  10 test cases; `[traits]` 59 assertions in 8 test cases; full suite 759
  assertions in 123 test cases; strict C++11 `clang++`/`g++` syntax checks on
  `tests/cxx11_smoke.cpp` clean; strict Clang 23 `-Weverything` on
  `tests/size.cpp` without `-Wno-unsafe-buffer-usage` clean; changed lines
  clang-format clean and `git diff --check` clean; QA probes verified
  availability for vector+array, vector+vector, vector+deque, vector+list,
  vector+C-array, C-array-only, and C-array+forward_list combinations,
  unsized/nested/const/temporary/input ranges, no iterator increments in
  `size()`/`empty()`, and C++11 runtime behavior.
- Gates: laudse advisory `Minimal. Ship.` after unifying
  `owning_view::size()` on `range_size` and retaining the plan-mandated
  `all_views_sized`/`has_size` helpers; cpp-reviewer `APPROVED` with accepted
  out-of-contract minor notes; clean-code-reviewer `APPROVED` with accepted
  notes; qa-engineer `APPROVED` with non-blocking notes.
- Accepted notes (non-blocking): add an explicit vector+C-array static probe
  (single C-array plus mixed runtime check currently cover the same behavior)
  and a direct `empty()` assertion on a `std::forward_list` zip; latent
  predicate mismatch where `is_sized_view<owning_view<C-array>>` is true but
  `owning_view::size()` only accepts `has_member_size` (arrays never reach
  `owning_view` through the public API); direct `zip_view<>` instantiation sees
  vacuous `all_views_sized`/`std::min({})` and `end_impl` already has the same
  vacuous-pack shape (out of contract; zero-arg `views::zip()` returns
  `empty_zip_view`); `empty()` requires equality-comparable component
  `begin()`/`end()` (same common-type assumption as the previous
  `size()`/`std::distance`, and the plan prescribes begin==end); optional
  one-line comment for the plan-mandated `has_size` alias; `empty_impl`
  evaluates all component pairs per plan; `size_impl` follows the file's
  `*_impl(index_sequence)` convention; clang-format 23 alignment deltas in new
  test file are version-skew relative to repo tooling.
- Advisory: laudse round 1 `Simplify` suggested removing `all_views_sized` and
  `has_size`; preserved because Task 9 Step 2 and Validation name them
  explicitly. The safe consistency cleanup (`owning_view::size()` using
  `range_size(container_)`) was applied. Re-review reported net `-0 lines
  possible`.

---

## Task 10: Reimplement `empty()` without `size()` — MERGED INTO TASK 9

- [x] Priority: P0
- [x] Area: `include/zip_view.hpp`

This task was merged into Task 9. `empty()` calls `size()`, so
constraining `size()` (Task 9) without reimplementing `empty()` in the
same commit leaves a broken intermediate build for zips containing
non-sized ranges. See Task 9 steps 5–7 and its validation section.

---

## Task 11: Constrain decrement and random-access operations

- [x] Priority: P0
- [x] Area: `include/zip_view.hpp` (`basic_iterator`)
- [x] Preconditions: Task 6

### Description

After Task 6 fixes category computation, iterator member functions must
be SFINAE-enabled based on the actual `IterTuple` category, not on the
mutable iterator category.

### Steps

1. Recompute `is_bidirectional` and `is_random_access` from
   `iter_category` (which is now derived from `IterTuple`).
2. Keep the existing `template <bool B = is_random_access, typename
   std::enable_if<B, int>::type = 0>` pattern. Verify each
   random-access op uses `is_random_access`, each bidirectional op
   uses `is_bidirectional`. No changes needed beyond what Task 6 does.
3. The sentinel path provides no `operator-` at all (see Task 6.3).
   For the cheap path, `operator-` is always available when the
   iterator exists.
4. The sentinel-path `operator--` is enabled for all-bidirectional
   components but carries the documented precondition that it is only
   called on non-end iterators (see Task 6.3 and D6).
5. Document at the top of `basic_iterator` which operations are
   available in each strategy. Use a comment block, not enable-if
   tags on the comment.

### Validation

- `STATIC_REQUIRE` that `decltype(z.begin()) operator+=` exists for
  `zip(vector, vector)` and does NOT exist for `zip(vector, list)`.
- `[iterator_category]` filter passes.
- `[VBASE]`.

### Completion

- Validation: Debug `cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug` configure
  and build of `ZipViewTests`, `ZipViewExamples`, and `ZipViewCxx11Smoke` clean;
  `ctest --test-dir build --output-on-failure` 2/2 passed; C++11 smoke exits 0;
  focused `[iterator_category]` 11 assertions in 4 test cases; full suite 761
  assertions in 124 test cases; strict C++11 `clang++`/`g++` syntax checks on
  `tests/cxx11_smoke.cpp` clean; strict Clang 23 `-Weverything` on
  `tests/iter.cpp` without `-Wno-unsafe-buffer-usage` clean; changed lines
  clang-format clean and `git diff --check` clean; QA confirmed the
  `operator+=` detection is non-tautological and header Steps 1–5 were already
  satisfied by Task 6.
- Gates: laudse advisory `Minimal. Ship.`; cpp-reviewer `APPROVED` with one
  pre-existing documentation nit; clean-code-reviewer `APPROVED` with accepted
  Low notes; qa-engineer `APPROVED` with non-blocking notes.
- Accepted notes (non-blocking): optional negative `STATIC_REQUIRE`s using
  `asymmetric_range` for const-iterator `operator+=`, and for sentinel-path
  iterator-difference `operator-` / forward-only `operator--` were not added
  (plan validation requires only vector+list; the sentinel coverage gap is
  pre-existing from Task 6); optional rename of `vector_iterator`/`list_iterator`
  aliases and GIVEN/THEN wrapper around the scenario; trait placement in the
  top anonymous namespace matches `can_zip`; pre-existing strategy-comment nit
  where "no operator-" should say "no iterator-difference
  `operator-(basic_iterator)`" because `operator-(difference_type)` remains
  enabled via `is_random_access` on the sentinel path; full-file clang-format
  reports untouched pre-existing lines so only changed lines were formatted.
- Advisory: laudse reported net `-0 lines possible`; the `has_plus_equals`
  detection trait is the minimum C++11 probe and matches the existing
  `void_t` pattern. The pre-existing strategy-comment wording nit is recorded
  for future documentation cleanup.

---

## Task 12: Constrain `operator[]` to all-random-access zips

- [x] Priority: P0
- [x] Area: `include/zip_view.hpp`, `tests/edge.cpp`
- [x] Preconditions: Task 6

### Description

C++23 exposes subscript through `view_interface` only for random-access
ranges. The current `operator[]` uses `std::next` which is O(n) for
non-RA components and is non-standard.

### Steps

1. Replace the body with `*(begin() + idx)`. The iterator's `operator+`
   already enforces random-access via SFINAE from Task 11.
2. SFINAE-enable both const and non-const `operator[]` on
   `all_true<is_at_least_random_access<...>::value...>`.
3. Update tests using `zip[n]` where any component is not random-access
   to use `*std::next(zip.begin(), n)` instead. Verified sites:
   `tests/edge.cpp:79, 101, 136, 203, 228, 300-355` and
   `tests/temp.cpp:131-134`. (`tests/edge.cpp:491, 510` are
   vector+vector zips — random-access, keep them.)

### Validation

- Negative: `STATIC_REQUIRE(!has_subscript<zip_view<vector, list>>::value)`
  where `has_subscript` is a SFINAE detection trait.
- Positive: existing RA subscript tests still pass.
- `[VBASE]`.

### Completion

- Validation: Debug configure/build of `ZipViewTests`, `ZipViewExamples`, and
  `ZipViewCxx11Smoke` clean; `ctest` 2/2; C++11 smoke exits 0; focused
  `[subscript]` 4 assertions/1 case and `[edge]` 83 assertions/9 cases; full
  suite 765 assertions/125 cases; changed lines clang-format clean and
  `git diff --check` clean; strict Clang 23 `-Weverything` on `tests/edge.cpp`
  clean with project suppressions plus the existing lifetime-safety
  suppressions (untouched header lines trigger new lifetime warnings without
  them); strict C++11 clang++/g++ on `tests/cxx11_smoke.cpp` clean; QA probes
  verified mutable/const SFINAE, clean negative SFINAE error, owning/ref
  asymmetric behavior, and no remaining non-RA zip subscript sites.
- Gates: laudse advisory `Minimal. Ship.`; cpp-reviewer APPROVED (minor/nit
  notes); clean-code-reviewer APPROVED (Low notes); qa-engineer APPROVED
  (non-blocking notes).
- Accepted notes (non-blocking): optional in-tree test for asymmetric
  owning/ref range mutable-RA/const-forward subscript behavior not added;
  optional SFINAE template parameter rename `V` -> `I`; optional `THEN`
  wrapper around static assertions; local detection-trait duplication
  accepted; strict Clang evidence requires the existing lifetime-safety
  suppressions for pre-existing untouched header lines; plan validation uses
  lvalue-ref zips while owning-view-by-value behavior was verified out-of-tree
  only.
- Advisory: laudse reported net -0 lines; `all_random_access_iters` mirrors
  existing tuple-unpack traits and SFINAE is required so detection traits
  report false instead of hard-erroring; no findings.

---

## Task 13: Reimplement `front()`

- [x] Priority: P0
- [x] Area: `include/zip_view.hpp`
- [x] Preconditions: Task 6

### Description

`front()` should be `*begin()`, available whenever the zip is non-empty
and has begin/end. Do NOT rely on `subscripts(0, ...)`.

### Steps

1. Replace `front()` with `*begin()` for both const and non-const.
2. Preserve shallow constness: const `zip_view` returning const
   references through `ref_view` (where the underlying lvalue
   container's constness is captured in the iterator) is unchanged;
   `owning_view` const propagates to the underlying container.
3. Non-empty is a precondition; do not add empty-check overhead.

### Validation

- Existing `front()` tests pass.
- Add `front()` test on a `forward_list` zip (legal because forward
  iterators can be dereferenced once at begin).
- `[VBASE]`.

### Completion

- Validation: Debug configure and build of `ZipViewTests`,
  `ZipViewExamples`, and `ZipViewCxx11Smoke` clean; `ctest` 2/2 passed;
  smoke and examples exit 0; focused `[front]` test 4 assertions in 1
  test case and full suite 769 assertions in 126 test cases passed;
  changed lines clang-format clean and `git diff --check` clean; strict
  Clang 23 `-Weverything` on `tests/base.cpp` clean with project and
  lifetime-safety suppressions; QA verified `front()` is `*begin()` for
  const and non-const, preserves shallow constness through `ref_view`
  and const propagation through `owning_view`, and that the
  `forward_list` test guards the old random-access-only `subscripts(0)`
  implementation.
- Gates: laudse advisory `Minimal. Ship.`; cpp-reviewer APPROVED
  (optional test nit); clean-code-reviewer APPROVED (Low notes);
  qa-engineer APPROVED (non-blocking notes).
- Accepted notes (non-blocking): Optional `front() == *begin()`
  equivalence and `std::ranges::views::zip` comparison assertions were
  not added; optional const-front mutability assertion not added
  (existing `tests/edge.cpp` and `tests/temp.cpp` cover const-front
  values and mutability); strict Clang evidence uses existing
  lifetime-safety suppressions for the pre-existing warning baseline.
- Advisory: laudse reported net -0 lines; the test-only scenario is
  minimal and the header already implemented `front()` as `*begin()`.

---

## Task 14: Constrain `back()` to cheap-path (all random-access common) zips

- [x] Priority: P0
- [x] Area: `include/zip_view.hpp`, `tests/edge.cpp`
- [x] Preconditions: Task 6, Task 11

### Description

`back()` currently uses `subscripts(size() - 1, ...)`, which underflows
on empty zips and is O(n) for non-RA components. C++23
`view_interface::back()` requires `bidirectional_range && common_range`,
and a multi-view `zip_view` is only a `common_range` when every
component is random-access and sized (verified against libc++:
`zip(vector, list)` is not common, so C++23 has no `back()` there).
Restricting `back()` to the cheap path is D6.

### Steps

1. SFINAE-enable both `back()` overloads when:
   - `all_true<is_at_least_random_access<...>::value...>` and
   - `all_true<is_common_range<View>::value...>`.
   (This is exactly the cheap-path condition from Task 6.1, i.e. D6.)
2. Implementation: `auto it = end(); --it; return *it;`. Valid in the
   cheap path because the pre-clipped end is decrementable and yields
   the lockstep-last element even for unequal-length ranges. The
   sentinel path never reaches `back()` (SFINAE), and its `--` on end
   iterators is forbidden anyway (Task 6.3).
3. Remove tests that call `back()` on zips containing any
   non-random-access or non-common component (see Task 1 step 2 for the
   site list; this includes `std::forward_list` AND `std::list` zips).
4. Add negative detection tests:
   `STATIC_REQUIRE(!has_back<zip_view<vector, forward_list>>::value)`
   and `STATIC_REQUIRE(!has_back<zip_view<vector, list>>::value)`
   (the latter matches verified C++23 behavior).

### Validation

- Positive: `back()` works on all-random-access common zips
  (vector/deque/array) and returns the lockstep-last element for
  unequal-length ranges.
- Negative: `back()` does not exist for zips containing `std::list` or
  `std::forward_list`.
- `[VBASE]`.

### Completion

- Validation: Debug configure/build of `ZipViewTests`, `ZipViewExamples`, and
  `ZipViewCxx11Smoke` clean; `ctest` 2/2 passed; C++11 smoke exited 0; focused
  `[back]` 21 assertions in 3 test cases and `[edge]` 94 assertions in 10 test
  cases; full suite 780 assertions in 127 test cases; changed lines
  clang-format clean and `git diff --check` clean; strict Clang 23
  `-Weverything` on `tests/edge.cpp` clean with project and local
  lifetime-safety suppressions; QA out-of-tree C++11/C++23 probe confirmed
  mutable and const `back()` presence for random-access common zips and absence
  for list/forward_list; no remaining non-RA/non-common runtime `back()` tests.
- Gates: laudse advisory `Minimal. Ship.`; cpp-reviewer `APPROVED`
  (non-blocking nits: `has_back` only probes mutable overload; duplication
  accepted); clean-code-reviewer `APPROVED` (non-blocking Medium/Low notes:
  `has_back` probes only mutable overload; const `forward_list`/asymmetric
  negative unprobed in-tree though QA verified const negative out-of-tree;
  negative fixture mixes `list<double>` and `forward_list<int>` element types;
  repeated `REQUIRE` blocks could use a helper; duplication with
  `tests/iter.cpp` accepted); qa-engineer `APPROVED` (non-blocking notes:
  unrelated `.codegraph/.gitignore` must not be staged; const-negative
  hardening optional; duplicated helper acceptable; Homebrew Clang 23 baseline
  warnings require suppressions).
- Accepted notes (non-blocking): Optional in-tree const-negative coverage for
  `forward_list`/asymmetric range; optional trait helper/`has_const_back`;
  fixture element type consistency and repeated assertion helper are cosmetic;
  detection-trait duplication between `tests/edge.cpp` and `tests/iter.cpp`
  accepted; strict Clang 23 evidence requires existing lifetime-safety
  suppressions for pre-existing warning baseline; do not commit unrelated
  `.codegraph/.gitignore`.
- Advisory: laudse reported net -0 lines; test-only change; header already
  satisfied Steps 1-2 from Task 6 (`back()` SFINAE on
  `mutable_cheap_tag`/`const_cheap_tag` and `end(); --it; return *it;`);
  `vector+forward_list` negative detection is the only new coverage; no
  non-RA/non-common runtime `back()` tests existed to remove.

---

## Task 15: Make `owning_view` move-only

- [x] Priority: P0
- [x] Area: `include/zip_view.hpp`, `tests/temp.cpp`
- [x] Preconditions: none (can run in parallel with iterator work)

### Description

C++23 `std::ranges::owning_view` is move-only. The current
`owning_view` defines copy ctor and copy assignment (lines 133–136 and
142), diverging from the standard. This affects `zip_view` copyability
and `std::is_copy_constructible` results.

### Steps

1. Mark `owning_view` copy constructor and copy assignment as deleted:

   ```cpp
   owning_view(owning_view const&) = delete;
   owning_view& operator=(owning_view const&) = delete;
   ```

2. Keep move constructor and move assignment defaulted (or explicit
   with `noexcept` from container's nothrow traits — keep current
   form).
3. Do not change `ref_view` — it remains copyable; rebinding lvalue
   reference semantics matches `std::ranges::ref_view`.

### Validation

- Static:
  - `STATIC_REQUIRE(std::is_copy_constructible<gst::ranges::zip_view<
      std::vector<int>&, std::vector<int>&>>::value)` (ref-backed).
  - `STATIC_REQUIRE(!std::is_copy_constructible<gst::ranges::zip_view<
      std::vector<int>, std::vector<int>>>::value)` (owning).
  - `STATIC_REQUIRE(std::is_move_constructible<gst::ranges::zip_view<
      std::vector<int>, std::vector<int>>>::value)`.
- Grep tests for assignment of owning zips and update them to use
  move-construction or in-place direct construction.
- `[temporaries]` filter passes.

### Completion

- Validation: Debug configure/build of `ZipViewTests`, `ZipViewExamples`,
  and `ZipViewCxx11Smoke` is clean; `ctest` passes 2/2; the C++11 smoke
  binary exits 0; focused `[temporaries]` passes 24 assertions in 9 test
  cases; the full suite passes 783 assertions in 128 test cases; changed
  lines are clang-format clean and `git diff --check` is clean; strict
  Clang 23 `-Weverything` on `tests/temp.cpp` passes with project and
  lifetime-safety suppressions (without `-Wno-unsafe-buffer-usage`);
  strict C++11 clang++/g++ checks pass; QA trait and negative-compile
  probes confirm ref-backed zips remain copyable/copy-assignable/movable,
  owning zips have copy constructor and copy assignment deleted while
  move/noexcept behavior is preserved, `ref_view` stays copyable,
  conditional `noexcept` is preserved for throwing-move containers, and
  behavior matches `std::ranges::views::zip`.
- Gates: laudse advisory `Minimal. Ship.`; cpp-reviewer APPROVED (nits:
  optional GIVEN/WHEN/THEN shape and runtime move check); clean-code-reviewer
  APPROVED (Medium/Low notes); qa-engineer APPROVED (non-blocking notes).
- Accepted notes (non-blocking): optional in-tree assertions for
  `!is_copy_assignable` / `is_move_assignable` (and ref-backed
  assignability) were not added, though QA verified deletion via negative
  compile probes; optional comment placement/reword near the deleted
  `owning_view` copy assignment; hardcoded trait expectations were kept
  instead of comparing to `std::ranges`; optional rule-of-zero removal of
  the five explicit `= default` `zip_view` special members was deferred to
  preserve Task 16's prescribed form; strict Clang 23 evidence requires
  existing baseline suppressions; the pre-existing
  `benchmarks/nest.cpp:337` compile failure is unrelated (corrected: it
  was a regression introduced by Phase 6, fixed in Task 33); Task 16 Steps
  1-3 were applied early in Task 15 to make the owning zip trait truthful,
  and Task 16's move-only-container validation and plan bookkeeping remain
  open.
- Advisory: laudse reported net -0 lines required (net -5 optional via
  rule-of-zero); early Task 16 special-member defaults are the minimum
  needed for Task 15 trait assertions to be truthful.

---

## Task 16: Default the `zip_view` special members

- [x] Priority: P0
- [x] Area: `include/zip_view.hpp`
- [x] Preconditions: Task 15

### Description

Manual ctors at lines 473–483 silently make `zip_view` copyable even
when `storage_tuple` is move-only (after Task 15). The result is type
traits that lie. (`explicit operator bool()` STAYS per reversed D4 —
C++23 `view_interface` provides it.)

### Steps

1. Replace all `zip_view` special members with `= default`:

   ```cpp
   zip_view(zip_view const&) = default;
   zip_view(zip_view&&) = default;
   ~zip_view() = default;
   zip_view& operator=(zip_view const&) = default;
   zip_view& operator=(zip_view&&) = default;
   ```

2. Defaulted special members will be implicitly deleted when
   `storage_tuple` is move-only, which is the correct outcome.
3. Drop `noexcept` annotations on the defaulted members — the compiler
   computes them automatically.

### Validation

- `STATIC_REQUIRE(!std::is_copy_constructible<...>)` for an owning zip
  over move-only container (`std::vector<std::unique_ptr<int>>`).
- `STATIC_REQUIRE(std::is_move_constructible<...>)` for the same.
- `[VBASE]`.

### Completion

- Validation: Debug configure/build of ZipViewTests, ZipViewExamples, and
  ZipViewCxx11Smoke clean; ctest passes 2/2; C++11 smoke exits 0; focused
  `[temporaries]` passes 28 assertions in 10 test cases; full suite passes 787
  assertions in 129 test cases; changed lines are clang-format clean and
  `git diff --check` is clean; strict Clang 23 `-Weverything` passes on
  `tests/temp.cpp` with baseline lifetime-safety suppressions and without
  `-Wno-unsafe-buffer-usage`; strict C++11 clang++/g++ checks on
  `tests/cxx11_smoke.cpp` pass; QA probes confirmed the new trait checks fail on
  the pre-Task-15 header, verify nothrow move behavior, and match
  `std::ranges::views::zip` for ref-backed copy/assignment; `zip_view` Steps
  1-3 landed early in the Task 15 commit (`05c2a81`) and are preserved in
  `1e3f7b6`, so `include/zip_view.hpp` has no Task 16 diff.
- Gates: laudse advisory `Minimal. Ship.`; cpp-reviewer `APPROVED`
  (non-blocking nits on combined coverage, pre-existing format line, and
  bookkeeping); clean-code-reviewer `APPROVED` (Low notes on optional scenario
  folding and title wording); qa-engineer `APPROVED` (non-blocking notes).
- Accepted notes (non-blocking): optional folding of the move-only scenario
  into the Task 15 scenario (move-only storage and assignment assertions kept
  distinct); optional runtime move-construct/move-assign assertion for owning
  move-only zips beyond compile-time traits; optional assertion on the
  deduced `views::zip(std::move(v))` type (`zip_view<vector<unique_ptr<int>>&&>`,
  same `owning_view` traits); pre-existing clang-format version mismatch in
  `tests/temp.cpp:479-480` from Task 15/auto-format commit, while new lines are
  format-clean; C++23 `owning_view` copyability deviation recorded outside
  Task 16; GitLab CI unavailable locally.
- Advisory: laudse reported test-only increase of 20 lines, zero production
  lines, no header change; optional rule-of-zero note deferred; C++23
  `owning_view` copyability deviation recorded; no findings.

---

## Task 17: Lazy const-iterator instantiation

- [x] Priority: P0
- [x] Area: `include/zip_view.hpp`
- [x] Preconditions: Task 6

### Description

`using iterators_const = std::tuple<const_iter_t<Containers>...>` at
class scope (line 203) forces instantiation of const begin/end for every
`zip_view`, even when the user never calls const operations. This breaks
mutable-only ranges.

### Steps

1. Move `iterators_const` out of class scope. Either:
   - Make it a member alias inside the SFINAE'd `begin() const` and
     `end() const` definitions, OR
   - Replace with a `void`-yielding sentinel when
     `has_const_begin_end<Container>::value` is false for any component.
2. SFINAE-enable `zip_view::begin() const` and `zip_view::end() const`
   per stored view type, not per container: for `ref_view<C>` the const
   begin returns C's MUTABLE iterator (shallow constness), so the
   requirement is `has_begin_end<C>`; for `owning_view<C>` it is
   `has_const_begin_end<C>`. Implement as a detection trait over
   `view_t<Container> const&` rather than `has_const_begin_end<Container>`.
3. Same treatment for `const_iterator` typedef — make it a SFINAE'd
   inner template alias rather than always-defined.

### Validation

- New `tests/const.cpp`:
  - Define a custom range with mutable `begin()`/`end()` only.
  - Construct `gst::ranges::views::zip(r)` and iterate. Should compile.
- Existing const-correctness tests pass.
- `[VBASE]`.

### Completion

- Implementation: `zip_view` now derives a lazy `const_zip_state` from
  `has_const_begin_end<view_t<Containers>>`, yielding a `void` sentinel for
  invalid const iteration and guarding `begin()/end()/front() const` plus the
  const `begin_impl`/`end_impl` helpers; `const_iterator` is a SFINAE'd alias
  template; `owning_view` const `begin()/end()` became member templates so
  mutable-only rvalue ranges instantiate; `all_random_access_iters<void>` is
  explicitly false.
- Validation: reconfigured CMake to pick up `tests/const.cpp`; build of
  ZipViewTests, ZipViewExamples, and ZipViewCxx11Smoke clean; ctest 2/2;
  `[const]` 8 assertions in 1 test case; full suite 795 assertions in 130 test
  cases; C++11 smoke and examples exit 0; mutable-only lvalue/rvalue probes
  compile; strict C++11 clang++/g++ and strict Clang 23 `-Weverything` on
  `tests/const.cpp` clean; `git clang-format --diff --staged` clean and
  `git diff --cached --check` clean; QA negative probe confirmed
  `tests/const.cpp` fails against the pre-Task-17 header and passes now.
- Gates: laudse round 1 `Simplify: X → Y` applied (folded helpers into
  `const_zip_state`, added class-scope `const_itr`, explicit void specialization
  for `all_random_access_iters`, reused `gst::detail::has_const_begin_end` in
  tests), round 2 `Minimal. Ship.`; cpp-reviewer `APPROVED`; clean-code-reviewer
  `APPROVED`; qa-engineer `APPROVED`.
- Accepted notes (non-blocking): `empty() const` and `operator bool() const`
  remain unguarded and hard-error on owning mutable-only ranges (follow-up
  suggested); `const_iterator` is now an alias template requiring
  `const_iterator<>` (plan-mandated; tests/iter.cpp updated); optional runtime
  const-iteration and mixed-rvalue trait test additions; clean-code Low notes on
  naming/comments and mixed test wording; laudse comment-plural nit; MSVC and
  GitLab CI not verified locally.
- Advisory: laudse reported simplification applied and no remaining findings;
  comment singular/plural nit cosmetic; C++11 header compatibility preserved.

---

## Task 18: Proxy reference type for classic `std::sort` support

- [x] Priority: P0
- [x] Area: `include/zip_view.hpp` (new `detail::zip_reference`),
  `tests/proxy.cpp` (new)
- [x] Preconditions: Task 6

### Description

To make `std::sort(z.begin(), z.end(), cmp)` portable across libstdc++,
libc++, and MSVC, the iterator must return an lvalue-assignable proxy
reference. A bare `std::tuple<T&...>` prvalue from `operator*()` works
on libstdc++ today by accident (tuple has rvalue `operator=`), but is
not portable.

This task introduces `detail::zip_reference<Refs...>` (where `Refs...`
are the actual component reference types, e.g. `int&`, `std::string&`,
`std::vector<bool>::reference`).

### Steps

1. Define `detail::zip_reference<Refs...>` in the header, publicly
   inheriting from `std::tuple<Refs...>`:

   ```cpp
   template <typename... Refs>
   class zip_reference : public std::tuple<Refs...> {
   public:
     using std::tuple<Refs...>::tuple;  // inherit constructors — C++11 OK

     // assignment writes through to the underlying refs componentwise
     // (std::tuple<Refs...>::operator= already assigns through
     // reference elements; declaring our own hides the base's so that
     // zip_reference-to-zip_reference assignment is unambiguous)
     zip_reference& operator=(zip_reference const& other) {
       std::tuple<Refs...>::operator=(other);
       return *this;
     }
     zip_reference& operator=(zip_reference&& other) {
       std::tuple<Refs...>::operator=(std::move(other));
       return *this;
     }
     zip_reference& operator=(
       std::tuple<typename std::remove_reference<Refs>::type...> const& v);
     zip_reference& operator=(
       std::tuple<typename std::remove_reference<Refs>::type...>&& v);

     // swap so std::swap(*a, *b) works: componentwise write-through
     friend void swap(zip_reference a, zip_reference b) { /* ... */ }
   };
   ```

   Why inheritance: `std::get<N>(*it)` must keep working — it appears
   ~306 times in the existing tests and in the C++11 smoke target.
   `std::get` is only overloaded for `std::tuple`/`std::pair`/
   `std::array`, and adding an overload to `namespace std` for a user
   type is undefined behavior. With public inheritance, `std::get<N>`
   deduces through the derived-to-base conversion and works unchanged.
   Conversion to the value tuple (needed by classic algorithms doing
   `value_type tmp = std::move(*it)`) comes for free from
   `std::tuple`'s converting constructor, so no user-defined conversion
   operator is needed.

2. Specialize `std::tuple_size` and `std::tuple_element` for
   `detail::zip_reference<Refs...>` in namespace `std` (legal:
   specializing std templates for user-defined types). This enables
   structured bindings; the `get` used by structured bindings is found
   via ADL through the `std::tuple` base. This is the one place we add
   to `std::`.
3. Change `basic_iterator::reference` (Task 6 step 6.5) from
   `std::tuple<Refs...>` to `detail::zip_reference<Refs...>`.
4. Change `operator*()` to return a `zip_reference` by value.
5. Re-verify `iter_swap`: with a proper proxy reference, `using
   std::iter_swap; iter_swap(get<Is>(...), get<Is>(...))` still works
   the same — we swap underlying iterators, not the proxy.
6. Re-verify `iter_move`: still returns `tuple<T&&...>`, not
   `zip_reference&&`. Move semantics route through the underlying
   iterators directly.
7. **vector<bool> note**: `std::vector<bool>::reference` is a proxy
   type (not a real lvalue). `zip_reference<std::vector<bool>::reference, int&, ...>`
   stores it by value in the tuple, and assignment via the
   proxy works through `vector<bool>::reference::operator=`. This is
   the design that makes `vector<bool>` zip both readable AND
   assignable, satisfying D1.

### Validation

- New `tests/proxy.cpp` tagged `[proxy]`:
  - Construct a zip of two `std::vector<int>`s. Verify that
    `std::sort(z.begin(), z.end(), [](auto a, auto b) {
       return std::get<0>(a) < std::get<0>(b);
     })` compiles and sorts both vectors together.
  - Same with `std::stable_sort`.
  - `std::iter_swap(z.begin(), z.begin() + 1)` compiles and swaps both
    components.
  - `vector<bool>` test: zip a `vector<bool>` and a `vector<int>`,
    assign `std::get<0>(*it) = true;` and verify the underlying
    `vector<bool>` bit changed.
  - Structured binding: `auto [a, b] = *it;` and
    `auto& [a, b] = *it;` work as expected.
- `[algorithms]` filter still passes.
- `[VBASE]`.

### Completion

- Implementation (`include/zip_view.hpp`): added `detail::zip_reference<Refs...>`
  publicly inheriting `std::tuple<Refs...>` with inherited tuple constructors,
  componentwise write-through assignment (`assign_from` uses a non-const view of
  the temporary proxy so `std::vector<bool>::reference` writes work pre-C++23),
  componentwise friend `swap`, and element-assignability-gated templated tuple
  assignment operators (implicit copy/move assignment is conditionally deleted
  through the tuple base). Specialized `std::tuple_size` and
  `std::tuple_element` for `detail::zip_reference`; added C++23+ only
  `std::basic_common_reference` specializations for proxy/tuple/proxy pairs
  (guarded with `> 202002L`, deliberately not C++20, because enabling them there
  makes `std::indirectly_readable`/`input_range`/`ranges::equal` reject
  `zip_view`). Routed `zip_iter_reference` through `zip_reference`; `iter_move`,
  `iter_swap`, and `empty_zip_view` unchanged.
- Tests: new `tests/proxy.cpp` (`[proxy]`) covers `std::sort`,
  `std::stable_sort`, `std::iter_swap`, `std::swap` on proxies, `vector<bool>`
  element and whole-tuple assignment, structured bindings (`auto [a, b]`,
  `auto&& [a, b]`, named-lvalue `auto& [a, b]`), and C++23-gated
  `indirectly_writable`/`sortable` concept checks (mutable positive, const and
  owning-rvalue const_iterator negative). `tests/cxx11_smoke.cpp` gained a C++11
  `vector<bool>` proxy scenario covering copy assignment, whole-tuple
  assignment, `std::get` element assignment, classic `std::sort` with a functor,
  and ADL `swap`.
- Validation: Debug configure/build of `ZipViewTests`, `ZipViewExamples`, and
  `ZipViewCxx11Smoke` clean; ctest passes 2/2; focused `[proxy]` passes 36
  assertions in 1 test case; `[algorithms]` passes 204 assertions in 47 test
  cases; full suite passes 831 assertions in 131 test cases; C++11 smoke and
  examples exit 0; strict clang++/g++ C++11 checks on `tests/cxx11_smoke.cpp`
  pass; strict Clang 23.1.8 `-Weverything` passes on `tests/proxy.cpp` with
  baseline suppressions and without `-Wno-unsafe-buffer-usage`; C++20 guard
  probe passes on clang++ and g++; C++23 parity probe matches
  `std::ranges::zip_view` concept results; changed lines are clang-format clean
  and `git diff --check` is clean.
- Gates: laudse advisory `Minimal. Ship.` after one mechanical simplification
  round (non-const assignment operators delegate to const overloads);
  cpp-reviewer `APPROVED` after fixing a blocking C++20 guard regression;
  clean-code-reviewer `APPROVED` after adding the guard rationale comment and
  clarifying comments; qa-engineer `APPROVED` after fixing its two blocking
  findings (pre-C++23 `vector<bool>` proxy assignment; false
  `indirectly_writable`/`sortable` for const-element zips).
- Accepted notes (non-blocking): plan validation's literal
  `auto& [a, b] = *it;` cannot bind a non-const lvalue reference to the prvalue
  proxy (C++23 `std::views::zip` rejects the same form); tests cover the valid
  `auto`, `auto&&`, and named-lvalue forms. In C++23 `*it = std::pair<int,
  int>{...}` is rejected because proxy `operator=` hides the tuple base's pair
  assignment; `std::views::zip` accepts it (plan only requires value-tuple
  assignment). `std::basic_common_reference` arity mismatch hard-errors
  instead of SFINAE-removing. Declared `operator=`/friend `swap` remain
  unconstrained so `std::swappable<zip_reference<const int&, const int&>>` is
  true even though `sortable<const_iterator>` is correctly false. C++20 probe
  is not a permanent CI target. MSVC and GitLab CI are unverified locally
  (GitHub origin only, no `.gitlab-ci.yml`/`glab`). Optional aliases/renames not
  applied (`assignable_if`, `v` -> `value`), and minor comment/wording nits
  recorded.
- Advisory: laudse round 1 only requested delegating non-const `operator=` to
  the const overloads (applied); swap_impl kept because it needs the index
  sequence; const-qualified assignment and `basic_common_reference`
  specializations justified for ranges interoperability; the
  `std::pair` assignment gap and basic_common_reference arity hard-error are
  noted above.

---

## Task 19: Input-range support

- [x] Priority: P0
- [x] Area: `include/zip_view.hpp`, `tests/input.cpp` (new)
- [x] Preconditions: Task 6 (sentinel design), Task 18 only if shared
  reference type matters (it does — share it).

### Description

D3 requires full input-range support. After Task 6 introduced the
sentinel iterator design, this is feasible.

### Steps

1. Verify Task 6's category metafunction returns
   `std::input_iterator_tag` when any component is input-only.
2. Verify Task 6's sentinel path does NOT pre-traverse the input
   range. The sentinel `end_impl` calls `end()` on the underlying
   range once and stores it. This is fine for input ranges (single
   pass).
3. Disable multipass-requiring operations for input zips. The existing
   SFINAE on `operator--`, `operator+=`, `operator-`, `operator[]`,
   relational operators (Task 11) already covers this since input is
   neither bidir nor RA.
4. `operator==` between two non-end input iterators: this is
   problematic in general for input ranges (multi-pass is forbidden),
   but C++23 `zip_view`'s iterator does provide equality. The
   pragmatic answer: keep tuple-equality comparison; document that
   comparing two non-end iterators of an input zip is only valid when
   they refer to the same physical position (which is the standard
   input-iterator contract).
5. Add a custom input-only range type in `tests/input.cpp`:

   ```cpp
   class single_pass_range { /* exposes begin/end with iterator_category
                                = std::input_iterator_tag */ };
   ```

6. Tests tagged `[input]`:
   - Zip `single_pass_range{...}` and `std::vector<int>`.
   - Range-based for, accumulate into a vector. Verify all elements
     visited exactly once.
   - Verify `decltype(z.begin())::iterator_category` is
     `std::input_iterator_tag`.
   - Verify `STATIC_REQUIRE(!has_subscript<...>::value)` and
     `STATIC_REQUIRE(!has_decrement<...>::value)`.

### Validation

- `[input]` filter passes.
- `[VBASE]`.

### Completion

- Validation: cmake configure picked up `tests/input.cpp`; Debug build of
  `ZipViewTests`, `ZipViewExamples`, and `ZipViewCxx11Smoke` clean; ctest passes
  2/2; focused `[input]` passes 18 assertions in 1 test case; `[algorithms]`
  passes 204 assertions in 47 test cases; `[iterator_category]` passes 11
  assertions in 4 test cases; full suite passes 849 assertions in 132 test
  cases; C++11 smoke and examples exit 0; strict C++11 clang++/g++ compile
  `tests/cxx11_smoke.cpp` clean; strict Clang 23.1.8 `-Weverything` passes
  `tests/input.cpp` with baseline lifetime-safety suppressions and without
  `-Wno-unsafe-buffer-usage`; `git clang-format --diff --staged` and
  `git diff --cached --check` are clean. Steps 1-3 were verified against
  existing behavior: category falls back to `std::input_iterator_tag`, input
  zips take the sentinel path and call `end()` once without pre-traversal, and
  multipass operations stay SFINAE-gated. Step 4 is a documentation comment on
  `basic_iterator::equals`; production code has no semantic change. The new
  `tests/input.cpp` covers lvalue and owning input-only zips, exactly-once
  visits with a pre-traversal counter, category, and disabled subscript and
  decrement.
- Gates: laudse advisory `Minimal. Ship.` after one simplification round
  (unified fixture constructors, removed duplicate sentinel end check and
  direct-iterator self-test GIVEN, marked unused fixture members); cpp-reviewer
  `APPROVED` (non-blocking comment-precision nit); clean-code-reviewer
  `APPROVED` (Low notes only); qa-engineer `APPROVED` (non-blocking notes only).
- Accepted notes (non-blocking): comment wording at `include/zip_view.hpp`
  attaches the single-pass restriction to input-only zips on the sentinel path
  although forward non-common ranges share the path; both zipped components in
  the input test have length 3, so stop-at-shortest on input zips is not
  exercised locally; only subscript and decrement are statically probed among
  the disabled multipass operations; the owning input range test does not count
  visits (lvalue case does); `has_subscript` duplicate in `tests/input.cpp` is
  per-translation-unit convention; the C++23 `iterator_concept` versus backport
  `iterator_category` mapping is intentional; `[VBASE]` is process shorthand,
  not a Catch2 tag; MSVC and GitLab CI are unavailable locally, header change
  is comment-only.
- Advisory: laudse confirmed the remaining tests are the Task 19 minimum, the
  owning range-for covers a distinct path, and the header comment documents
  Step 4; no findings.

---

## Task 20: Verify all components in mutating algorithm tests

- [x] Priority: P1
- [x] Area: `tests/algo.cpp`
- [x] Preconditions: Tasks 6, 18

### Description

Several algorithm tests verify only the first component after a
mutating algorithm. A bug in component-wise assignment, swap, move, or
partitioning of other ranges could pass unnoticed.

### Steps

1. Add a shared helper in `tests/algo.cpp` or a new
   `tests/test_helpers.hpp`:

   ```cpp
   template <typename Keys, typename Payloads>
   void assert_pairs_match(Keys const& keys, Payloads const& payloads,
                           std::function<int(int)> key_to_payload);
   ```

2. For every mutating algorithm test (`std::ranges::fill`,
   `std::ranges::generate`, `std::ranges::partition`,
   `std::ranges::sort`, `std::ranges::move`, `std::ranges::copy`):
   - After the algorithm, assert that ALL components reached the
     expected state, not just the first.
   - For sort and partition, use distinct keys and check that
     payloads remain associated with their original keys.
3. Convert existing single-component checks to multi-component checks
   in `tests/algo.cpp` lines around 656–698 and 1185–1191 (and any
   other similar spots — grep for `assert.*\.front\(\)` style
   single-component verifications after a mutating algorithm).

### Validation

- `[algorithms]` filter passes.
- `[VBASE]`.

### Completion

- Validation: `git clang-format --diff --staged` and `git diff --cached --check`
  clean; build of ZipViewTests, ZipViewExamples, and ZipViewCxx11Smoke succeeds;
  ctest passes 2/2; focused `[algorithms]` passes 213 assertions in 47 test
  cases; full ZipViewTests passes 863 assertions in 132 test cases;
  ZipViewCxx11Smoke and ZipViewExamples exit 0; strict PATH clang++ 23.1.8
  C++23 `-Weverything` baseline-suppression compile of `tests/algo.cpp` passes
  without `-Wno-unsafe-buffer-usage`; strict C++11 clang++/g++ checks on
  `tests/cxx11_smoke.cpp` pass.
- Gates: laudse advisory `Minimal. Ship.` (round 1 `Simplify` applied: helper
  body uses `std::ranges::equal` with `std::views::transform`; `<iterator>`
  restored alongside `<ranges>` after C++ gate; optional nth_element
  `values[3]` check kept); cpp-reviewer `APPROVED` after round 1
  `CHANGES_REQUESTED` (added all-component assertions for three-container
  `for_each` and nested/temporary nested `for_each` scenarios; restored
  `<iterator>`; optional `string_view`/`.at` nit applied); clean-code-reviewer
  `APPROVED` (Medium/Low notes); qa-engineer `APPROVED` (no blocking findings).
- Accepted notes (non-blocking): helper parameter `KeyToPayload` is generic
  instead of the plan's illustrative `std::function<int(int)>`, allowing string,
  float, char, and short payload mappings; `assert_pairs_match` reports bare
  false on mismatch (weaker diagnostics, noted by cpp and clean-code);
  clean-code Low notes (name_for_key rebuilds its `std::string_view` array per
  call, helper name, duplicate THEN title harmless); nth_element
  payload-association check is an extra beyond the plan's named scenarios;
  QA optional coverage notes (partition/nth_element oracle does not assert key
  multiset uniqueness; partial_sort/unique unspecified tails; multi-component
  `std::ranges::move` not exercised; plain `std::ranges::copy` absent); MSVC and
  GitLab CI unavailable locally; `[VBASE]` is plan shorthand for
  configure/build/ctest/examples/smoke, not a Catch2 tag.
- Advisory: laudse round 1 simplification applied (helper loop replaced with
  `std::ranges::equal` + `std::views::transform`, `<iterator>` to `<ranges>`
  later restored for IWYU); no remaining cuts; kept optional nth_element
  `values[3]` assertion.

---

## Task 21: Replace comment-only "should not compile" tests with `STATIC_REQUIRE`

- [x] Priority: P1
- [x] Area: `tests/edge.cpp` (specifically around lines 496–499,
  525, 550–554), or a new `tests/const.cpp`
- [x] Preconditions: Task 6

### Description

Several tests document forbidden mutations with `// Should not compile`
comments. Comments do not prevent regressions.

### Steps

1. Add helper aliases at file scope:

   ```cpp
   template <typename T>
   using ref_t = decltype(std::get<0>(*std::declval<T&>().begin()));
   ```

2. Replace each comment-only check with `STATIC_REQUIRE`:
   - For a const underlying vector zip:
     `STATIC_REQUIRE(!std::is_assignable<ref_t<ZipT>, int>::value)`.
   - For a mutable underlying vector zip:
     `STATIC_REQUIRE(std::is_assignable<ref_t<ZipT>, int>::value)`.
   - For a const `zip_view` over lvalue mutable vector
     (shallow-const through `ref_view`): assignment should still be
     allowed → `STATIC_REQUIRE(std::is_assignable<...>)`.
   - For a const `zip_view` over owned temporary vector: assignment
     should be forbidden → `STATIC_REQUIRE(!std::is_assignable<...>)`.
3. Keep runtime mutation checks where they add value (e.g., assert
   the underlying container actually changed when assignment is
   allowed).

### Validation

- Tests build.
- Locally invert one `STATIC_REQUIRE` and confirm the build breaks at
  that line, then restore it. (Sanity check; do not commit the
  inversion.)
- `[VBASE]`.

### Completion

- Validation: Debug configure and build of `ZipViewTests`,
  `ZipViewExamples`, and `ZipViewCxx11Smoke` clean; ctest passes 2/2;
  `ZipViewCxx11Smoke` and `ZipViewExamples` exit 0; focused
  `[const_correctness]` passes 33 assertions in 3 test cases; `[edge]`
  passes 94 assertions in 10 test cases; full suite passes 871 assertions
  in 133 test cases; strict C++11 clang++/g++ checks on
  `tests/cxx11_smoke.cpp` pass; strict Clang 23.1.8 C++23 `-Weverything`
  syntax check on `tests/edge.cpp` passes with the baseline suppressions
  and without `-Wno-unsafe-buffer-usage`; `git clang-format --diff
  --staged` and `git diff --cached --check` are clean. The inversion sanity
  check was performed on temporary copies outside the repository: inverting
  a positive assertion failed at the owning-lvalue line
  (`is_assignable<int&, int>` true), and inverting a negative assertion
  failed at the const-vector line (`is_assignable<const int&, int>` false);
  the repository copy remained untouched and the inversion was never
  committed.
- Gates: laudse advisory `Minimal. Ship.` after round 1 `Simplify` deleted
  the redundant runtime lines at `tests/edge.cpp:651-653`; cpp-reviewer
  `APPROVED`; clean-code-reviewer `APPROVED`; qa-engineer `APPROVED` with
  no blocking findings.
- Accepted notes (non-blocking): plan line numbers 496–499/525/550–554
  were stale after earlier tasks, so the checks were updated in place in
  `tests/edge.cpp` rather than adding a new `tests/const.cpp` (which
  already exists from Task 17); duplicate static assertion across per-site
  replacements kept deliberately; optional `component_ref_t<T, I>` naming
  or consistency between `ref_t<decltype(zipped)>` and raw
  `decltype(std::get<1>(*zipped.begin()))` not applied; runtime
  write-through assertions kept per plan step 3; `auto elem = *zipped.begin()`
  copies a tuple of references and write-through still works; same-line
  braces at `tests/edge.cpp:691` are clang-format-compliant; stale
  `// Remains unchanged` comment at line 595 and "a lvalue" wording at line
  672 left; new scenario keeps the `[const_correctness]` tag (while
  `tests/const.cpp` uses `[const]`); MSVC and GitLab CI remain unverified
  locally.
- Advisory: laudse round 1 `Simplify` cut the trivial runtime lines after
  the two `STATIC_REQUIRE`s; declined advisory to fold the repeated
  `!is_assignable` sites because the plan asked for per-site replacement;
  optional runtime checks retained to link compile-time claims with
  observed mutation.

---

## Task 22: Remove `sizeof(gst_zipped) == sizeof(std_zipped)` assertions

- [x] Priority: P2
- [x] Area: `tests/edge.cpp` (lines around 33–36, 50–53, 73–76,
  95–98, 130–133)
- [x] Preconditions: none

### Description

`std::ranges::zip_view`'s layout is implementation-defined. Size
equality is not a behavioral guarantee and breaks across stdlib
implementations and debug builds.

### Steps

1. Delete each `STATIC_REQUIRE(sizeof(gst_zipped) == sizeof(std_zipped))`.
2. Do not replace with anything else if the surrounding test already
   checks `empty()`, `size()`, and iteration parity. If it does not,
   add such semantic checks.

### Validation

- `[VBASE]`.

### Completion

- Validation: Debug build of ZipViewTests, ZipViewExamples, and
  ZipViewCxx11Smoke clean; ctest passes 2/2; `[edge]` passes 89
  assertions in 10 test cases (down from 94 after deleting the five size
  assertions); `[const_correctness]` passes 33 assertions in 3 test
  cases; full suite passes 866 assertions in 133 test cases (down from
  871); ZipViewCxx11Smoke and ZipViewExamples exit 0; strict C++11
  clang++/g++ checks on `tests/cxx11_smoke.cpp` pass; strict Clang 23
  `-Weverything` passes on `tests/edge.cpp` with baseline suppressions
  and without `-Wno-unsafe-buffer-usage`; `git diff --cached --check`
  and `git clang-format --diff --staged` are clean; no instance-size
  `sizeof` assertions remain on zipped views anywhere in the repo.
- Implementation: deleted the five `THEN("The sizes of the whole
  instances should be equal")` blocks containing
  `REQUIRE(sizeof(gst_zipped) == sizeof(std_zipped))` in
  `tests/edge.cpp` (plan wording said `STATIC_REQUIRE` and listed stale
  line hints; actual assertions were runtime `REQUIRE` in `THEN`
  blocks). No replacements were added because each surrounding `GIVEN`
  already checks `empty()`/`size()` parity against
  `std::ranges::views::zip` and element/front parity; iteration parity
  is covered by existing tests elsewhere in the suite.
- Gates: laudse advisory `Minimal. Ship.`; cpp-reviewer `APPROVED`
  (non-blocking nits on optional explicit empty-range `begin() == end()`
  check and plan wording); clean-code-reviewer `APPROVED` (no Critical/
  High/Medium; optional Low notes); qa-engineer `APPROVED` with no
  blocking findings.
- Accepted notes (non-blocking): plan hint text says `STATIC_REQUIRE`
  and stale line ranges while the removed assertions were runtime
  `REQUIRE`s in `THEN` blocks; no replacements needed because semantic
  checks already cover empty/size/iteration behavior; optional
  per-`GIVEN` explicit empty-range `begin() == end()` parity assertion
  not added (covered suite-wide); `std_zipped` remains used for size
  parity so no unused-variable exposure; MSVC and GitLab CI cannot be
  verified locally (GitHub-only origin, no `.gitlab-ci.yml`/`glab`);
  `[VBASE]` is shorthand for configure/build/ctest/examples/smoke.
- Advisory: laudse reported a pure deletion of non-guaranteed layout
  checks, surrounding semantic checks cover behavior, no replacements
  added per Step 2, and no other size-equality assertions remain
  repo-wide.

---

## Task 23: Update README and examples

- [x] Priority: P1
- [x] Area: `README.md`, `examples/example.cpp`
- [x] Preconditions: Tasks 1, 6, 9, 12, 14, 15, 16, 18, 19

### Description

After the semantic fixes, documentation must accurately describe what
is supported.

### Steps

1. Reflect each item from the Task 1 "Compatibility scope" section in
   `README.md`.
2. Update the iterator category section: input ranges are supported
   (no longer "forward fallback").
3. Update the API availability table:
   - `size()` requires all sized.
   - `operator[]` requires all random-access.
   - `back()` requires all random-access + all common (C++23 parity).
   - `front()` requires non-empty (always available; on input-only zips
     this is a documented extension — std `view_interface::front`
     requires forward).
   - `explicit operator bool()` is available (C++23 parity via
     `view_interface`).
4. Update the algorithms section:
   - `std::ranges::sort`, `std::ranges::stable_sort` supported.
   - Classic `std::sort` supported on random-access common zips, via
     the proxy reference type (Task 18).
5. Remove any documentation of `gst::detail::*` from user-facing
   examples. If `make_index_sequence` or `index_sequence` appears in
   `README.md` or `examples/example.cpp`, replace with a public helper
   or restructure the example to avoid the internal types entirely.
6. Keep examples C++11-compatible. No generic lambdas, no `auto`
   parameter types (except where allowed in C++14+ which we forbid).

### Validation

- Build examples.
- C++11 smoke target still builds.
- Visually compare README claims against the test surface: every
  README claim must have at least one corresponding test.

### Completion

- Validation: `cmake --build build --target ZipViewTests ZipViewExamples
  ZipViewCxx11Smoke --parallel` clean; ctest passes 2/2; focused `[input]`
  passes 23 assertions in 1 test case; full `ZipViewTests` passes 871
  assertions in 133 test cases; `ZipViewCxx11Smoke` and `ZipViewExamples` exit
  0; strict C++11 `/usr/bin/c++` and `g++` checks with
  `-Wall -Wextra -Werror` pass on `tests/cxx11_smoke.cpp` and
  `examples/example.cpp`; README C++11 snippets compile; strict Clang 23.1.8
  C++23 `-Weverything` check on `tests/input.cpp` passes with baseline
  suppressions and without `-Wno-unsafe-buffer-usage`;
  `git clang-format --diff --staged` and `git diff --cached --check` are clean;
  `rg` finds no `gst::detail::` references in README or examples.
- Gates: laudse advisory `Minimal. Ship.` (round 1 `Simplify` deduplicated
  README claims and fixed "ordering comparisons" wording; round 2
  `Minimal. Ship.`); cpp-reviewer `APPROVED` after round 1
  `CHANGES_REQUESTED` (added `has_less` trait and moved `front()` checks to
  unconsumed single-pass zips); clean-code-reviewer `APPROVED` (Low notes
  only); qa-engineer `APPROVED` (no blocking findings).
- Accepted notes (non-blocking): `tests/input.cpp` touched beyond the stated
  README/example area to keep the README `front()` extension claim backed by a
  test; assertion counts shifted 28 -> 23 for `[input]` and 876 -> 871 overall
  after moving `front()` THENs into sibling WHEN blocks; README API availability
  table added, input-only `front()` extension documented per plan; README
  `Requires`/Notes layout mixes runtime precondition with compile-time
  constraints and `view_interface` wording is "parity via" vs direct
  implementation; optional negative assertions for `+=`/`-=` and const `front`
  not added; vector<bool> value_type/reference wording follows Task 1 while
  header derives from `decltype(*it)` (behaviorally identical, probes
  verified); `--` grouped under multipass wording though bidirectional;
  MSVC and GitLab CI not run locally (only GitHub origin, no
  `.gitlab-ci.yml`/`glab`); strict `example.cpp` `-Weverything` needs the
  header baseline suppressions.
- Advisory: Laudse round 1 removed duplicated compatibility bullets, example
  closing bullet, and changed wording to "ordering comparisons"; round 2 kept
  remaining compatibility bullets, API table as single authority, C++11
  `tuple_printer` recursion, and `tests/input.cpp` front checks.

---

## Task 24: Clean up CMake options for tests, examples, and benchmarks

- [x] Priority: P2
- [x] Area: `CMakeLists.txt`, `tests/CMakeLists.txt`,
  `examples/CMakeLists.txt`, `benchmarks/CMakeLists.txt`
- [x] Preconditions: none

### Description

Top-level configure always descends into `benchmarks/` and fetches
Google Benchmark, even for test-only builds. This slows CI.

### Steps

1. In root `CMakeLists.txt`:

   ```cmake
   option(ZIP_VIEW_BUILD_TESTS "Build zip_view tests" ON)
   option(ZIP_VIEW_BUILD_EXAMPLES "Build zip_view examples" ON)
   option(ZIP_VIEW_BUILD_BENCHMARKS "Build zip_view benchmarks" OFF)
   ```

2. Guard each `add_subdirectory(...)` with its option.
3. Update `README.md` build instructions to mention the options.
4. Update benchmark CI workflow (Task 30) to set
   `-DZIP_VIEW_BUILD_BENCHMARKS=ON`.

### Validation

- Default configure does not fetch google-benchmark.
- `-DZIP_VIEW_BUILD_BENCHMARKS=ON` builds the benchmark target.

### Completion

- Validation: fresh Debug default configure succeeds, fetches Catch2, does
  not fetch Google Benchmark, and exposes no `ZipViewBenchmark` target; the
  default build of `ZipViewTests`, `ZipViewExamples`, and
  `ZipViewCxx11Smoke` succeeds; `ctest` passes 2/2; the C++11 examples exit 0.
  A fresh Release configure with `-DZIP_VIEW_BUILD_BENCHMARKS=ON` fetches
  Google Benchmark v1.9.1 and no Catch2; building `ZipViewBenchmark` compiles
  all other benchmark translation units and then fails at the pre-existing
  `benchmarks/nest.cpp:337` nested-zip `operator[]` error, which is
  byte-identical to HEAD, documented in the Task 16 notes, and unrelated to
  this change (corrected: this was a regression introduced by Phase 6,
  fixed in Task 33). `git diff --cached --check` is clean and formatting is
  unchanged.
- Gates: laudse advisory `Minimal. Ship.`; C++ gate skipped because no C++
  source or header changed (only `CMakeLists.txt`, `README.md`, and
  `.github/workflows/benchmark.yml`); clean-code-reviewer `APPROVED`
  (non-blocking Medium/Low notes); qa-engineer `APPROVED` with no blocking
  findings.
- Accepted notes (non-blocking): the pre-existing `benchmarks/nest.cpp:337`
  compile failure prevents the benchmark target from fully building and is
  left for its own task (corrected: regression introduced by Phase 6,
  fixed in Task 33); the benchmark workflow could also pass
  `-DZIP_VIEW_BUILD_TESTS=OFF -DZIP_VIEW_BUILD_EXAMPLES=OFF` to avoid
  fetching Catch2 (step 4 only required the benchmarks flag); the README
  options section repeats default markers and its local benchmark recipe
  omits `-DCMAKE_BUILD_TYPE=Release`; an optional comment could note that
  `ZIP_VIEW_BUILD_TESTS` is the project switch rather than `BUILD_TESTING`;
  `CODE_COVERAGE=ON` with `ZIP_VIEW_BUILD_TESTS=OFF` defines no coverage
  targets (combination not exercised by CI); CodeQL no longer builds
  benchmarks (informational); MSVC and GitLab CI were not run locally;
  `[VBASE]` is shorthand for the configure/build/ctest/examples/smoke
  verification rather than a Catch2 tag.
- Advisory: laudse found no over-engineering and nothing to delete; C++ gate
  skipped as no C++ files changed; clean-code and QA found the option guards,
  defaults, README updates, and workflow flag minimal and correct for the
  task.

---

## Task 25: Fix duplicate Catch2 main

- [x] Priority: P2
- [x] Area: `tests/CMakeLists.txt`, `tests/main.cpp`
- [x] Preconditions: must be done together with Task 26 to avoid glob/main
  inconsistency.

### Description

`tests/main.cpp` defines `CATCH_CONFIG_MAIN` while
`tests/CMakeLists.txt` links `Catch2::Catch2WithMain` AND globs all
`.cpp` files. This is redundant.

### Steps

1. Delete `tests/main.cpp`.
2. Keep linking against `Catch2::Catch2WithMain`.
3. After Task 26 replaces the glob, ensure the explicit source list
   does NOT contain `main.cpp`.

### Validation

- `cmake --build build --target ZipViewTests --parallel`.
- `ctest --test-dir build --output-on-failure`.

### Completion

- Implementation: deleted the 14-line `tests/main.cpp` translation unit that
  defined `CATCH_CONFIG_MAIN`; Catch2 v3 supplies the single `_main` through the
  unchanged `Catch2::Catch2WithMain` link. `tests/CMakeLists.txt` was left on
  its `GLOB_RECURSE` list for this phase, so the deleted file is naturally
  excluded; Task 26 will replace it with an explicit list omitting both
  `main.cpp` and `cxx11_smoke.cpp` and remove the dead `REMOVE_ITEM` special
  case.
- Validation: Debug configure and `cmake --build build --target ZipViewTests
  --parallel` passed; `ctest --test-dir build --output-on-failure` passed 2/2;
  `ZipViewTests` passed 871 assertions in 133 test cases; `ZipViewCxx11Smoke`
  and `ZipViewExamples` exited 0; the binary links one `_main` from
  `libCatch2Maind.a`; a fresh disconnected configure/build linked the 12 test
  object files without `main.cpp.o` or `cxx11_smoke.cpp.o`.
- Gates: laudse advisory `Minimal. Ship.` (pure deletion, nothing to replace);
  cpp-reviewer `APPROVED` (single Catch2 entry point, builds clean);
  clean-code-reviewer `APPROVED` (Critical/High/Medium none); qa-engineer
  `APPROVED` (no blocking findings).
- Accepted notes (non-blocking): Task 25 was handled sequentially before Task 26
  so the intermediate commit is self-consistent; the Task 26 precondition
  remains mandatory before merge (explicit list omits `main.cpp` and
  `cxx11_smoke.cpp`, dead `REMOVE_ITEM` removed with rationale kept as a
  comment, and the "would shadow Catch2WithMain" comment reworded). Orphan
  `main.cpp.o`/`cxx11_smoke.cpp.o` objects in an existing build directory are
  harmless and excluded from the link line. MSVC and GitLab CI were not run
  locally; coverage was not exercised.
- Advisory: laudse confirmed no further cut; tests/ now contain one `main` in
  `tests/cxx11_smoke.cpp`, kept on its own C++11 target.

---

## Task 26: Replace CMake source globbing with explicit lists

- [x] Priority: P2
- [x] Area: `tests/CMakeLists.txt`, `examples/CMakeLists.txt`,
  `benchmarks/CMakeLists.txt`
- [x] Preconditions: Task 25 (coordinate to avoid `main.cpp` re-entry)

### Description

`file(GLOB_RECURSE ...)` is known to miss newly added files until
manual reconfigure.

### Steps

1. Replace globs with explicit source lists. For tests, after Task 25:

   ```cmake
   set(ZIP_VIEW_TEST_SOURCES
     base.cpp algo.cpp edge.cpp iter.cpp temp.cpp
     traits.cpp constraints.cpp proxy.cpp input.cpp const.cpp
     empty.cpp
   )
   add_executable(ZipViewTests ${ZIP_VIEW_TEST_SOURCES})
   ```

   Adjust to actual filenames present after Tasks 5, 7, 17, 18, 19.
2. Same for examples and benchmarks.
3. If keeping a glob anywhere is unavoidable, add `CONFIGURE_DEPENDS`.

### Validation

- Configure and build all enabled targets.
- Add a new test file in a follow-up and verify it is picked up only
  after editing the explicit list (proves the glob brittleness is
  gone).

### Completion

- Replaced `file(GLOB_RECURSE ...)` with explicit lists in all three
  files: `ZIP_VIEW_TEST_SOURCES` (12 files, excludes `cxx11_smoke.cpp`
  and the deleted `tests/main.cpp`), `ZIP_VIEW_EXAMPLE_SOURCES`
  (`example.cpp`), `ZIP_VIEW_BENCHMARK_SOURCES` (6 files). The dead
  `list(REMOVE_ITEM ... cxx11_smoke.cpp)` is removed and the exclusion
  is now structural; the stale "shadow Catch2WithMain" comment was
  reworded to say `cxx11_smoke.cpp` has its own `main()`. Sources are
  relative names resolved via `CMAKE_CURRENT_SOURCE_DIR`. No
  `CONFIGURE_DEPENDS` is needed since no glob remains in these files.
- Validation: `cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug` rc=0;
  build of `ZipViewTests`, `ZipViewExamples`, `ZipViewCxx11Smoke`
  rc=0; ctest 2/2 passed; `ZipViewTests` 871 assertions in 133 cases;
  smoke and examples exit 0. Test pickup probe: a probe
  `tests/*.cpp` file on disk but absent from the list is not compiled
  (no object, not in `build.make`); after adding it to
  `ZIP_VIEW_TEST_SOURCES` it builds and its test runs; the probe was
  removed and the suite passes 871/133 again. Benchmark probe with
  `-DZIP_VIEW_BUILD_BENCHMARKS=ON -DZIP_VIEW_BUILD_TESTS=OFF
  -DZIP_VIEW_BUILD_EXAMPLES=OFF` configures rc=0, compiles 5 benchmark
  objects, and stops only at the pre-existing `benchmarks/nest.cpp:337`
  error, which reproduces unchanged at HEAD without this change
  (corrected: regression introduced by Phase 6, fixed in Task 33).
  Coverage build (`-DCODE_COVERAGE=ON`) still configures, builds and
  runs. Strict C++11 syntax checks of `tests/cxx11_smoke.cpp` pass with
  `/usr/bin/c++` and `g++` (`-Wall -Wextra -Werror`).
- Gates: laudse `Minimal. Ship.`; C++ gate skipped (only CMake files
  changed, no C++ source or header); clean-code `APPROVED`; QA
  `APPROVED`.
- Accepted notes: the single-element `ZIP_VIEW_EXAMPLE_SOURCES` list is
  kept for sibling consistency with the tests/benchmarks lists; the
  optional "add new test files here" comment was not added; the root
  `CMakeLists.txt:47` `file(GLOB_RECURSE ...)` for the `clang-format`
  target is outside Task 26's area and left as-is; the
  `benchmarks/nest.cpp:337` failure is pre-existing and unrelated
  (corrected: regression introduced by Phase 6, fixed in Task 33);
  orphan objects from `tests/main.cpp` and the probe remain only in the
  existing `build/` directory and are never on the link line. MSVC and
  GitLab CI were not run locally.
- Advisory: laudse found nothing blocking and confirmed the lists match
  the files on disk.

---

## Task 27: Fix sanitizer link flags and add a CI sanitizer job

- [x] Priority: P2
- [x] Area: `CMakeLists.txt`, `.github/workflows/tests.yaml`
- [x] Preconditions: none

### Description

The current sanitizer option adds compile flags but not link flags.
UBSan/ASan require both. The current `add_compile_options(...)` also
leaks flags to third-party FetchContent targets (Catch2,
google-benchmark) and can break their builds.

### Steps

1. Switch from global `add_compile_options(...)` to target-scoped
   options:

   ```cmake
   if(ENABLE_SANITIZERS AND (CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang"))
     target_compile_options(ZipViewTests PRIVATE
       -fsanitize=address,undefined -fno-omit-frame-pointer)
     target_link_options(ZipViewTests PRIVATE
       -fsanitize=address,undefined)
   endif()
   ```

2. Apply to examples/benchmarks only when those targets exist
   (controlled by Task 24's options).
3. Add a CI job to `.github/workflows/tests.yaml`:

   ```yaml
   sanitizers:
     runs-on: ubuntu-latest
     steps:
       - uses: actions/checkout@v4
       - name: Configure
         run: cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug
              -DENABLE_SANITIZERS=ON
              -DZIP_VIEW_BUILD_BENCHMARKS=OFF
       - name: Build tests
         run: cmake --build build --target ZipViewTests --parallel
       - name: Test
         run: ctest --test-dir build --output-on-failure
   ```

### Validation

- Local sanitizer build and test pass.
- CI job is green on the next PR.

### Completion

- `CMakeLists.txt`: `option(ENABLE_SANITIZERS ...)` moved into the
  "Build options" block (still inside the `GNU|Clang` guard). The old
  global `add_compile_options(-fsanitize=address,undefined)` is
  replaced by a target-scoped block at the end of the file:

  ```cmake
  if(ENABLE_SANITIZERS AND (CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang"))
    foreach(ZIP_VIEW_SANITIZER_TARGET IN ITEMS ZipViewTests ZipViewExamples ZipViewBenchmark)
      if(TARGET ${ZIP_VIEW_SANITIZER_TARGET})
        target_compile_options(${ZIP_VIEW_SANITIZER_TARGET} PRIVATE
          -fsanitize=address,undefined -fno-omit-frame-pointer)
        target_link_options(${ZIP_VIEW_SANITIZER_TARGET} PRIVATE
          -fsanitize=address,undefined)
      endif()
    endforeach()
  endif()
  ```

  Flags now reach both compile and link of the project's own targets
  only, and the `if(TARGET ...)` guards handle any Task 24 combination.
  (Updated in Task 32: the list also carries `ZipViewCxx11Smoke`, see
  the Task 32 entry.)
- `.github/workflows/tests.yaml`: added a `sanitizers` job
  (`ubuntu-latest`, `actions/checkout@v4`) that configures with
  `-DCMAKE_BUILD_TYPE=Debug -DENABLE_SANITIZERS=ON
  -DZIP_VIEW_BUILD_BENCHMARKS=OFF`, builds
  `ZipViewTests ZipViewCxx11Smoke`, and runs `ctest` with
  `UBSAN_OPTIONS=halt_on_error=1:print_stacktrace=1`.
- Discovery: the previous `add_compile_options` block sat after all
  `add_subdirectory` calls, so `-DENABLE_SANITIZERS=ON` produced zero
  `fsanitize` occurrences in any `flags.make`/`link.txt`. The old
  option was a complete no-op rather than a leak to FetchContent
  targets; the plan's "leaks flags" wording is inaccurate. The new
  code fixes the no-op and keeps third-party targets clean.
- Validation: sanitizer Debug build configures and builds rc=0;
  `fsanitize` appears only in `ZipViewTests`/`ZipViewExamples`
  `flags.make`/`link.txt` (and `ZipViewBenchmark` when enabled), with
  zero hits under `_deps/` (Catch2, Google Benchmark). Under
  `UBSAN_OPTIONS=halt_on_error=1:print_stacktrace=1`, ctest passed
  2/2, the full suite passed 871 assertions in 133 cases, examples
  exited 0, and there were zero sanitizer reports.
  `-DENABLE_SANITIZERS=OFF` produces zero `fsanitize` lines and passes
  ctest 2/2. All subprojects `OFF` with sanitizers `ON` configures
  cleanly. The workflow YAML parses; jobs are `build` and
  `sanitizers`. A UB probe confirms the job fails on ASan errors
  (exit 134) and on UBSan UB with `halt_on_error=1` (without it, UBSan
  exits 0).
- Gates: laudse `Minimal. Ship.`; C++ gate skipped (only
  `CMakeLists.txt` and a workflow file changed, no C++ source or
  header); clean-code `APPROVED`; QA `APPROVED`.
- Accepted notes: the `sanitizers` job's Build step also builds
  `ZipViewCxx11Smoke` (required, since ctest registers it and would
  fail on a missing executable), and its Test step sets
  `UBSAN_OPTIONS` (required, since UBSan exits 0 by default);
  (corrected in Task 32: `ZipViewCxx11Smoke` was initially left out of
  the sanitizer target list although the job builds it, and is now
  instrumented, compile and link); the root-level
  target list and the `option()` placement inside the compiler guard
  are kept as the plan prescribes; the CI job's style differs from
  the sibling `build` job (hardcoded `build`, no `--config`, `env:`
  before `run:`) but is equivalent on a single-config Linux
  generator. Optional hardening not taken: `-fno-sanitize-recover=all`
  and `ASAN_OPTIONS`. macOS has no LeakSanitizer and local GCC 15
  sanitizer binaries hang at startup even for a trivial program, so
  Linux LSan and the GCC runtime are unverified locally; MSVC,
  GitHub Actions execution, and GitLab CI (none configured) were not
  run locally; `benchmarks/nest.cpp:337` is pre-existing and
  unreachable from the new job (corrected: regression introduced by
  Phase 6, fixed in Task 33).
- Advisory: laudse endorsed the `foreach` loop, the `UBSAN_OPTIONS`
  env, the added `ZipViewCxx11Smoke` build target, the compiler-ID
  guard, and keeping the job separate from the `build` matrix.

---

## Task 28: Fix CodeQL workflow

- [x] Priority: P2
- [x] Area: `.github/workflows/codeql-analysis.yml`
- [x] Preconditions: Task 24

### Description

The workflow references undefined `matrix.os` and
`${{ env.PROJECT_NAME }}` and builds all targets including benchmarks.

### Steps

1. Remove `vcvarsall: ${{ contains(matrix.os, 'windows' )}}` (the job
   runs only Ubuntu) or hard-code to `false`.
2. Replace `${{ env.PROJECT_NAME }}` with the actual options:

   ```bash
   cmake -S . -B ./build \
     -G "${{ matrix.generator }}" \
     -DCMAKE_BUILD_TYPE=${{ matrix.build_type }} \
     -DZIP_VIEW_BUILD_TESTS=ON \
     -DZIP_VIEW_BUILD_EXAMPLES=OFF \
     -DZIP_VIEW_BUILD_BENCHMARKS=OFF
   ```

3. Build `ZipViewTests` explicitly.

### Validation

- Workflow syntax check.
- CI run on PR.

### Completion

- `.github/workflows/codeql-analysis.yml`: removed
  `vcvarsall: ${{ contains(matrix.os, 'windows' )}}` (undefined
  `matrix.os`), replaced the `${{ env.PROJECT_NAME }}`-based configure
  flags with the real options (`-DZIP_VIEW_BUILD_TESTS=ON
  -DZIP_VIEW_BUILD_EXAMPLES=OFF -DZIP_VIEW_BUILD_BENCHMARKS=OFF`), and
  restricted the build step to `--target ZipViewTests`. The dropped
  `..._PACKAGING_MAINTAINER_MODE` and `..._ENABLE_COVERAGE` flags were
  never defined by this project, so they were inert even after fixing
  the variable name.
- Validation: `ruby -ryaml` parses the workflow; jobs `["analyze"]`;
  all 9 `${{ }}` references resolve against the matrix keys and
  `./.github/actions/setup_cache` still receives its 4 required
  inputs. No `matrix.os`, `PROJECT_NAME`, or `vcvarsall` remains.
  A local configure with the workflow's exact options under
  `-G "Ninja Multi-Config"` succeeded with TESTS=ON, EXAMPLES=OFF,
  BENCHMARKS=OFF; `--target ZipViewTests` built and passed 871
  assertions in 133 cases. The scratch build contains no `benchmarks/`
  or `examples/` subdirectories, so the pre-existing
  `benchmarks/nest.cpp:337` failure cannot be reached (corrected:
  regression introduced by Phase 6, fixed in Task 33). The same
  configure/build/test was reproduced with GCC 15 as well as the
  default AppleClang.
- Gates: laudse `Minimal. Ship.`; C++ gate skipped (only a workflow
  YAML changed, no C++ source or header); clean-code `APPROVED`; QA
  `APPROVED`.
- Accepted notes: `matrix.packaging_maintainer_mode` is now a dead
  matrix axis feeding only the `setup_cache` cache key; it was kept
  because that local action declares it `required: true`, and removing
  it is recorded as a follow-up touching both files. `-DCMAKE_BUILD_TYPE`
  is inert under `Ninja Multi-Config` (kept per the plan). The Build
  step omits `--parallel` and does not build `ZipViewCxx11Smoke`
  (matches plan step 3; CodeQL analysis will not see the C++11
  compile path). Configure runs before CodeQL init and `init@v3` has
  no explicit `build-mode`; both pre-existing and the plan froze step
  order. `benchmarks/nest.cpp:337` is pre-existing and unreachable now
  (corrected: regression introduced by Phase 6, fixed in Task 33).
- Advisory: laudse confirmed nothing in the diff is removable within
  the area; the packaging-maintainer-mode input is a future cleanup
  across the workflow and `.github/actions/setup_cache/action.yml`.
- Environment limit: GitHub Actions and CodeQL cannot run locally, so
  the "CI run on PR" validation item is only verifiable on a real PR;
  `actionlint` and `yamllint` are not installed locally.

---

## Task 29: Make auto-format workflow check-only on PRs

- [x] Priority: P2
- [x] Area: `.github/workflows/auto-clang-format.yml`
- [x] Preconditions: none

### Description

The workflow currently formats in-place and commits back on push and
PR. This fails on forks, creates noisy commits, and can trigger loops.

### Steps

1. For pull requests, run `clang-format --dry-run --Werror` (or the
   equivalent CMake `clang-format` target with check mode).
2. Remove `EndBug/add-and-commit` entirely. Make the format check a
   required status check.
3. Keep the local CMake `clang-format` target for developer use.

### Validation

- PR runs no longer attempt to commit.
- A misformatted PR fails CI with a clear diff.

### Completion

- Implementation (`.github/workflows/auto-clang-format.yml`): the
  `DoozyX/clang-format-lint-action@v0.13` step is now check-only
  (`inplace: false`), which makes the action's `run-clang-format.py`
  print a unified diff and exit 1 rather than rewrite files. The
  `EndBug/add-and-commit` step and its `GITHUB_TOKEN` env are
  removed, so no commit or push path remains. Triggers are narrowed to
  `main` for `push` and `pull_request` to match the sibling workflows,
  the job id is `format`, the lint step is named
  `Check formatting`, and both the pinned version and the check-only
  flag carry why-comments.
- Version pin: the action's `clangFormatVersion` input is pinned to
  `'18.1.8'` (the Docker image at `@v0.13` ships clang-format 5
  through 18.1.8; the default `'18'` is a symlink) and
  `.pre-commit-config.yaml` now uses
  `pre-commit/mirrors-clang-format` `rev: v18.1.8` (pip installs
  `clang-format==18.1.8`) in place of the `pocc/pre-commit-hooks`
  clang-format hook, which used whatever `clang-format` was on PATH.
  Developer and CI formatting therefore agree by version.
- Reformat: six tracked C/C++ files (`include/zip_view.hpp`,
  `tests/algo.cpp`, `tests/const.cpp`, `tests/cxx11_smoke.cpp`,
  `tests/edge.cpp`, `tests/input.cpp`) were reformatted with
  clang-format 18.1.8 so the new check passes. Whitespace-stripped
  token md5 equals HEAD for all six: formatting only, no semantic
  change. The repo `.clang-format` and the local CMake `clang-format`
  target are unchanged.
- Validation: clang-format 18.1.8 (`--dry-run --Werror --style=file`)
  fails 0 of 21 tracked `*.cpp`/`*.hpp` files, using both the CI wheel
  binary and the pre-commit hook environment binary (both report
  18.1.8). `pre-commit validate-config` passes and
  `pre-commit run clang-format --all-files` passes without modifying
  the tree. Both YAML files parse (ruby `YAML.load_file`): the
  workflow has jobs `["format"]` and the expected `with:` inputs.
  Simulating the action's own `run-clang-format.py` on a clean copy:
  `--inplace False` prints `Processing 21 files` and exits 0 on the
  formatted tree, and exits 1 with a `--- original` / `+++ reformatted`
  diff on a misformatted probe without modifying it; `--inplace True`
  still rewrites files (the old behavior). `cmake --build build
  --target ZipViewTests ZipViewExamples ZipViewCxx11Smoke --parallel`
  rc=0; ctest 2/2 passed; `ZipViewTests` 871 assertions in 133 cases
  rc=0; `ZipViewCxx11Smoke` exit 0; `ZipViewExamples` exit 0. Strict
  C++11 `-Wall -Wextra -Werror -Iinclude -fsyntax-only
  tests/cxx11_smoke.cpp` passes under `/usr/bin/c++` and `g++`; strict
  `clang++ -std=c++23 -Weverything -Werror` syntax checks pass for
  `tests/algo.cpp`, `tests/const.cpp`, `tests/input.cpp`,
  `tests/edge.cpp`. `git diff --cached --check` clean.
- Gates: laudse `Minimal. Ship.` (three rounds, final pin round
  endorsing the mirrors swap as the fix rather than scope creep);
  C++ gate `APPROVED` (round 2, after the pin added reproducible
  18.1.8 evidence); clean-code `APPROVED` (round 2, after job rename,
  step name, and why-comments); QA `APPROVED`.
- Accepted notes: the plan step 2's "make the format check a required
  status check" is a GitHub branch-protection setting, not a repo
  file, so it remains a manual follow-up (the check context is
  `format`; an older `build` check must be retired). A config-only
  reconciliation of clang-format 18 vs 23 was measured and rejected:
  `AfterFunction=false` + `AlignAfterOpenBracket=AlwaysBreak` +
  `AlignOperands=DontAlign` would cut divergence from 12 files to 3
  but costs a ~3205-line whole-repo reformat and still leaves 3 files
  whose differences are version-hardcoded (`int(&)[3]` spacing,
  `noexcept(...) -> trailing`, template-template wrapping, macro-call
  wrapping), none reachable by any of ~75 knob/value combinations
  tried; pinning 18.1.8 avoids both. Follow-ups recorded, not done:
  `CMakeLists.txt` `find_program(CLANG_FORMAT_EXE ...)` stays
  unpinned, so a developer machine with clang-format 23 can reformat
  differently; `@v0.13` is a mutable tag (SHA pin optional); hook and
  workflow file-selection differ (`h,cpp,hpp` vs `\.(cpp|hpp)$`);
  `workflow_dispatch` / `types:` parity with sibling workflows;
  workflow `name: auto-clang-format` overstates the check-only
  behavior. GitHub Actions cannot be executed locally and no GitLab CI
  is configured, so the Docker image path is verified from upstream
  contents rather than by a live run.
- Advisory: laudse confirmed the `inplace: false` flip, the removal of
  `EndBug/add-and-commit`, and the pin as the minimal correct change;
  optional note that `inplace: false` is the action's default and could
  be omitted, kept as a visible statement of check-only intent.

---

## Task 30: Reduce benchmark workflow load on PRs

- [x] Priority: P2
- [x] Area: `.github/workflows/benchmark.yml`
- [x] Preconditions: Task 24

### Description

Benchmarks currently run a full architecture matrix with five
repetitions on every PR. Expensive and flaky as a correctness gate.

### Steps

1. On PRs, build benchmarks but run a smoke pass only
   (e.g., `--benchmark_min_time=0.05s --benchmark_repetitions=1`).
2. Keep full benchmark repetitions for pushes to `main`, scheduled
   runs, and `workflow_dispatch`.
3. Use `if: github.event_name != 'pull_request'` (or equivalent) on
   the full-run step.
4. After Task 24, configure PR benchmark builds with
   `-DZIP_VIEW_BUILD_BENCHMARKS=ON -DZIP_VIEW_BUILD_TESTS=OFF`.

### Validation

- PR workflow time decreases.
- Manual dispatch and scheduled runs still execute the full matrix.

### Completion

- Implementation: `.github/workflows/benchmark.yml` now configures with
  `-DZIP_VIEW_BUILD_BENCHMARKS=ON -DZIP_VIEW_BUILD_TESTS=OFF` (the job
  only builds `ZipViewBenchmark`, so Catch2 is no longer fetched). The
  single `Run Benchmarks` step is split into `Run Benchmarks (smoke)`
  (`if: github.event_name == 'pull_request'`, running only
  `--benchmark_min_time=0.05s`) and `Run Benchmarks (full)`
  (`if: github.event_name != 'pull_request'`, unchanged
  `--benchmark_repetitions=5 --benchmark_format=json
  --benchmark_out=benchmark_results.json`). `Upload Benchmark Results`
  gained `if: github.event_name != 'pull_request'`, and `merge-results`
  changed from `if: success()` to
  `if: success() && github.event_name != 'pull_request'`. `push-results`
  is unchanged.
- Validation: `ruby -ryaml -e 'YAML.load_file(...)'` parses the workflow
  (jobs `benchmark`, `merge-results`, `push-results`; events `push`,
  `pull_request`, `workflow_dispatch`). A standalone probe built against
  Google Benchmark v1.9.1 confirmed `--benchmark_min_time=0.05s` exits 0
  and emits console output, `--benchmark_repetitions=5` plus JSON output
  emits 5 iteration rows and 4 aggregate rows, and smoke emits 1
  iteration row and no aggregates. Simulating
  `.github/scripts/merge_benchmarks.py` over four arch artifact dirs
  showed the smoke JSON merges to an empty `[]` with "No benchmark data
  found" per arch, while the full JSON merges to populated results;
  that empty path is why PR upload and merge are skipped. A fresh
  configure with `-DZIP_VIEW_BUILD_BENCHMARKS=ON -DZIP_VIEW_BUILD_TESTS=OFF`
  produced `ZipViewBenchmark` and `ZipViewExamples` targets and no
  `ZipViewTests` target. `git diff --cached --check` clean; staged diff
  is 1 file, 11 insertions(+), 2 deletions(-).
- Gates: laudse `Minimal. Ship.` (round 2, after applying its round-1
  simplification to skip upload and merge on PRs and to drop the unused
  smoke flags and `--benchmark_repetitions=1`); C++ gate skipped because
  no C++ source or header changed; clean-code `APPROVED`; QA `APPROVED`.
- Accepted notes: the PR merge path is skipped because
  `merge_benchmarks.py` only emits rows for `run_type == 'aggregate'`
  with `aggregate_name == 'mean'`, and a smoke run has no aggregates; no
  comment was added on the workflow (clean-code Medium note recorded, not
  applied). `success()` on the `merge-results` `if` is redundant
  (GitHub applies an implicit success check) but harmless and kept. The
  two run steps repeat the `cd` and binary invocation; the split is
  intentional so CI logs name which path ran, matching the parenthetical
  step names in `examples.yaml`. The workflow has no `schedule:`
  trigger, so the plan's "scheduled runs still execute the full matrix"
  clause holds vacuously; the `!= 'pull_request'` guard would cover a
  future `schedule:` trigger. `benchmarks/nest.cpp:337` remains a
  pre-existing compile failure that blocks building `ZipViewBenchmark`
  locally; unrelated to this change (corrected: regression introduced by
  Phase 6, fixed in Task 33). `ZIP_VIEW_BUILD_EXAMPLES` stays ON
  by default, so examples are configured on the benchmark job but never
  built. GitHub Actions cannot be executed locally and `actionlint` is
  not installed, so the YAML was verified by Ruby parse and by tracing
  each event; no GitLab CI is configured.
- Advisory: laudse endorsed the two-step design over a single
  expression-built argument string, the unconditional
  `-DZIP_VIEW_BUILD_TESTS=OFF`, and confirmed that no downstream job or
  artifact consumer is left dangling when PRs skip upload and merge.

---

## Task 31: Fix signed overflow risks in benchmarks

- [x] Priority: P2
- [x] Area: `benchmarks/*.cpp`
- [x] Preconditions: none

### Description

Some benchmarks accumulate large sums into `int`. Signed overflow is
UB and invalidates benchmark results.

### Steps

1. Grep `benchmarks/` for `int sum`, `int total`, `int result`,
   `int acc` style accumulators in loops that iterate over many
   elements.
2. Change accumulators to `std::int64_t` (or `long long`).
3. Add `#include <cstdint>` where needed.
4. Verify `benchmark::DoNotOptimize(acc)` references the widened
   accumulator.

### Validation

- Release build succeeds.
- Smoke benchmark run produces sensible numbers (no negative sums for
  positive inputs).

### Completion

- Implementation: widened every `int` accumulator in `benchmarks/` to
  `long long` (13 sites: `loop.cpp` 14/28/45/66, `temp.cpp` 17/31,
  `nest.cpp` 49/201/240/288/334) and changed the `std::accumulate` init
  in `nest.cpp` from `0` to `0LL` so the accumulator type is deduced as
  `long long` rather than `int`. `DoNotOptimize` sites were already
  referencing the widened variables and were left untouched. The
  `static_cast<int>` casts in the 4-range benchmarks stay `int`: the
  operands come from zero-initialized `std::vector`s and cannot overflow.
  `long long` (not `std::int64_t`) needs no `<cstdint>` include, per the
  plan's step 2 and Laudse's simplification; the repo uses no
  `<cstdint>`. No header, test, example, or build file changed.
- Validation: clang-format 18.1.8 (`--dry-run --Werror --style=file`)
  over all 21 tracked `*.cpp`/`*.hpp`: 0 failures. Release benchmark
  configure rc=0; `--target ZipViewBenchmark` rc=2 with exactly one
  error and 0 warnings — the pre-existing `benchmarks/nest.cpp:337:18`
  nested-zip `operator[]` failure (see accepted notes; corrected:
  regression introduced by Phase 6, fixed in Task 33). Standalone `-O2`
  build and smoke run of `loop.cpp` + `temp.cpp` with Google Benchmark
  v1.9.1 ran all six benchmarks with sensible positive timings. QA
  additionally proved the defect and the fix: UBSan
  (`-fsanitize=undefined -fno-sanitize-recover=all`) reported signed
  overflow at `temp.cpp:20` and in `nest.cpp` at the pre-change types and
  none after; a numeric oracle showed the old sums wrapped
  (`1783293664` in `temp`, `-1604578624` in `nest`) where the new sums
  are correct (`499999500000`, `79999800000`). `-Wconversion`/
  `-Wsign-conversion` clean before and after.
- Gates: Laudse round 1 `Simplify: std::int64_t -> long long` (applied),
  round 2 `Minimal. Ship.`; C++ gate `APPROVED` (no blocker/major/minor);
  Clean Code `APPROVED`; QA `APPROVED`.
- Accepted notes: `benchmarks/nest.cpp:337` remains a pre-existing
  compile failure that reproduces identically at HEAD (corrected:
  regression introduced by Phase 6, fixed in Task 33), so the plan's
  "Release build succeeds" validation cannot be met locally or in the
  Benchmarks workflow until the nested-zip `operator[]` constraint gets
  its own task; 64-bit accumulation on the 32-bit matrix rows may shift
  timings and the `gh-pages` benchmark history was built on
  UB-invalid numbers, so a first-run re-baseline is expected once the
  build is green; Clean Code Medium note (duplicated type at
  `nest.cpp:87-89` / optional why-comment on `0LL`) and Low notes
  (`res` vs `sum` naming, asymmetric-looking `static_cast<int>`) left
  as-is; GitHub Actions, GitLab CI, MSVC, and the `x86_32`/`arm32`/
  `arm64` matrix rows were not executed locally.
- Advisory: Laudse endorsed the diff as the bare widening — 13
  accumulators plus the one `accumulate` init, no new includes, nothing
  speculative; net -0 lines possible.

---

## Task 33: Derive zip iterator category from iterator_concept

- [x] Priority: P0 (blocks Task 32)
- [x] Area: `include/zip_view.hpp`, `tests/traits.cpp`, `tests/iter.cpp`
- [x] Preconditions: none (must land before Task 32)

### Description

Phase 6 gated `operator[]`, `back()` and the cheap `end()` path on the
legacy `std::iterator_traits<Iter>::iterator_category`. Iterators such as
`std::ranges::iota_view<int,int>::iterator` report `input_iterator_tag`
there while their `iterator_concept` is `random_access_iterator_tag`, so
zips over such views degrade to input: nested `operator[]` vanishes (the
`benchmarks/nest.cpp:337` failure that earlier notes call pre-existing)
and `BM_GstZipWithTemporaries` regressed from 0.2 ns to 254429 ns.
Separately, `std::advance` dispatches on the legacy category, so it must
not be used to apply a count to a concept-random-access iterator.

### Steps

1. Add `detail::iterator_category_of<Iter>` and `iterator_category_of_t`
   after `is_at_least_random_access` (`include/zip_view.hpp:138`): prefer
   `Iter::iterator_concept` when present, else
   `std::iterator_traits<Iter>::iterator_category`; C++11 SFINAE with the
   file's own `void_t`.
2. Route `zip_iterator_category_impl` (`:145`, `:151`),
   `all_random_access_iters_impl` (`:536-537`) and `zip_use_cheap_end`
   (`:569-570`) through it; clamp the single-range result to
   `random_access_iterator_tag` so `std::contiguous_iterator_tag` never
   leaks.
3. Replace `std::advance` at `:748` (`advance_by`) and `:981`
   (`advance_iterator`) with `+=` and an explicit `difference_type` cast.
4. Add tests in `tests/traits.cpp` and `tests/iter.cpp`: helper concept
   path, fallback path (`int*`, `istream_iterator`), weakest-wins with
   iota, `zip_use_cheap_end` / `all_random_access_iters` traits, iota zip
   category + `operator[]` + `back()` + `end() - begin() == size()`, nested
   iota zip `operator[]` compared with `std::ranges::views::zip`, `-=`/`-`
   round-trip.
5. Do not add an `iterator_concept` member to `basic_iterator`.

### Validation

- Full suite, filters `[traits]`, `[iterator_category]`, `[nested]`,
  `[temporaries]`, `[iterator][back]`, `[algorithms]`; `ctest -R
  Cxx11Smoke`; strict C++11 syntax checks with `/usr/bin/c++` and `g++`;
  strict Clang 23 syntax check; clang-format 18.1.8 dry-run clean.
- Release benchmark configure `-DZIP_VIEW_BUILD_BENCHMARKS=ON
  -DZIP_VIEW_BUILD_TESTS=OFF`: `ZipViewBenchmark` now builds fully
  (including `benchmarks/nest.cpp`); `BM_GstZipWithTemporaries` back in
  the ns range and vector cheap-path benchmarks within 10 % of baseline
  `3b0c532`.

### Completion

- Implementation: added a C++11 SFINAE trait
  `detail::iterator_category_of<Iter>` plus `iterator_category_of_t<Iter>`
  after `is_at_least_random_access` (`typename Iter::iterator_concept` when
  that member type exists, otherwise
  `std::iterator_traits<Iter>::iterator_category`, probed on `Iter` because
  neither libc++ nor libstdc++ exposes `iterator_concept` through
  `iterator_traits`). Routed the three category readers through it
  (`zip_iterator_category_impl`, `all_random_access_iters_impl`,
  `zip_use_cheap_end`) and clamped the single-range category with
  `std::conditional` so `std::contiguous_iterator_tag` cannot leak. Replaced
  `std::advance` with `+=` plus an explicit `difference_type` cast in
  `basic_iterator::advance_one` (called from `advance_by`) and
  `zip_view::advance_iterator`. Two `#if defined(__clang__)` /
  `__has_warning("-Wunsafe-buffer-usage")` pragma regions extended or added
  so `+=` on pointer iterators compiles under `-Weverything -Werror`. No
  `iterator_concept` member added to `basic_iterator`; `zip_use_cheap_end`
  condition, `empty_zip_view` and `iter_swap` untouched.
- Tests: `tests/traits.cpp` gained iota cases in `zip_iterator_category
  keeps the weakest category` and a new `zip_use_cheap_end prefers
  iterator_concept over iterator_category` TEST_CASE; `tests/iter.cpp`
  gained local `has_subscript`, `has_const_subscript` and
  `has_iterator_subtraction` traits plus scenarios for iota zip category and
  `std::ranges::views::zip` parity, nested zip `operator[]`, cheap
  `end()`/`back()`, negative advance (`+=`, `-=`, `-`, `+ (-1)`), single-range
  `zip(vector)` category, and a `std::array`/C-array pointer-iterator
  scenario that instantiates both pragma-covered advance sites. Before the
  fix the suite failed with 15 `static assertion failed` errors and no
  cascading errors.
- Validation: build of `ZipViewTests`, `ZipViewCxx11Smoke`,
  `ZipViewExamples` clean; `ctest` 2/2; `./build/tests/ZipViewTests` 935
  assertions in 139 test cases (was 871/133); smoke and examples exit 0;
  strict C++11 (`/usr/bin/c++` and `g++`, `-Wall -Wextra -Werror`) rc=0;
  strict Clang 23.1.8 `-Weverything -Werror` rc=0 on `tests/iter.cpp`,
  `tests/traits.cpp` and all six `benchmarks/*.cpp` with the repo
  suppressions plus `-Wno-c2y-extensions` and
  `-Wno-lifetime-safety-intra-tu-{constructor-}suggestions` (they silence
  pre-existing Catch2/header noise, not the diff) and, for the benchmarks,
  the `benchmarks/CMakeLists.txt` flag set (`-Wno-global-constructors
  -Wno-weak-vtables -Wno-exit-time-destructors -Wno-switch-default`) for
  Google Benchmark; GCC 15 with the CI GCC flags
  rc=0 on the two test files; ASan+UBSan (`-DENABLE_SANITIZERS=ON`) build
  and 935/139 run rc=0; pinned
  clang-format 18.1.8 `--dry-run --Werror --style=file` rc=0. Benchmark gate
  (`-DCMAKE_BUILD_TYPE=Release -DZIP_VIEW_BUILD_BENCHMARKS=ON
  -DZIP_VIEW_BUILD_TESTS=OFF -DZIP_VIEW_BUILD_EXAMPLES=OFF`):
  `ZipViewBenchmark` builds fully, rc=0, 0 errors — `benchmarks/nest.cpp`
  compiles again. `BM_GstZipWithTemporaries` 0.240 ns (broken HEAD 254429 ns,
  baseline `3b0c532` 0.235 ns); `BM_GstNestedZipSubscriptAccess` 0.239 ns.
  Against a rebuilt `3b0c532` baseline binary, `gst`/`std` ratios changed
  1.010→0.960 (Iterate), 0.998→1.012 (Iterate4Ranges), 1.018→0.997
  (WithFind), 1.092→0.845 (WithSort), 1.001→0.991 (Increment),
  1.511→1.005 (NestedIterate2x2), 1.129→1.036 (2x2x2), 1.130→0.957
  (DeepNested), 0.970→0.999 (Transform), 1.000→1.004 (Temporaries) — every
  ratio improved or held.
- Gates: Laudse round 1 `Simplify:` (drop the redundant
  `!is_same<category, contiguous_iterator_tag>` assertion) → applied →
  round 2 `Minimal. Ship.`; C++ gate round 1 `CHANGES_REQUESTED`
  (`-Wunsafe-buffer-usage` on pointer-iterator `+=`, missing pointer-iterator
  test) → fixed → round 2 `APPROVED` (reviewer confirmed reverting either
  pragma region alone makes `tests/iter.cpp` fail); Clean Code `APPROVED`
  (Medium/Low notes only); QA round 1 `CHANGES_REQUESTED` (the plan risk
  record for concept/category divergence was missing from the accepted
  notes) → docs amended, no code change → round 2 `APPROVED`. QA
  independently reproduced the 15 `static assertion failed` errors at HEAD
  and ran mutation checks (reverting the `+=` sites fails `tests/iter.cpp`
  at the `-= 2` round-trip; removing the clamp fails the single-range
  category assertion).
- Accepted notes: the category now follows the C++20 `ITER_CONCEPT` rule,
  so concept/category divergences change behaviour — a zip over a prvalue
  `std::views::transform_view` (legacy category `input`, concept random
  access) gains `operator[]`, `back()`, `--`, `operator-` and the cheap
  `end()`. Verified against the HEAD header on AppleClang and Clang 23.1.8
  (input → random access); `zip` over `std::views::filter` was already
  bidirectional on this libc++ and did not change, and filter's category is
  not pinned in tests. The trait also trusts an iterator declaring
  `iterator_concept = random_access_iterator_tag` without the operations
  (documented contract). Absolute benchmark numbers drifted +10–18 % on both
  `gst` and `std` between runs (machine noise; the `gst`/`std` ratio is the
  signal, so the plan's "within 10 %" is judged on ratios). Folded/unfolded
  flips in `BM_*NestedZipAccumulate/ForEach/FindIf` hit `std` as well
  (optimizer artifact); re-measured with runtime bounds where folding cannot
  occur: `gst` 37.6/26.4/30.0 µs against `std` 44.5/34.6/22.8 µs and HEAD
  `gst` 237.7/233.0/188.9 µs. Guarded `if constexpr` runtime assertions are
  each backed by a `STATIC_REQUIRE` in the same scenario except
  `has_iterator_subtraction` (`tests/iter.cpp:1214-1223`), which is covered
  indirectly by the pinned random-access category and the unguarded
  `end() - begin()` in the pointer scenario. Clean Code notes not applied (non-blocking): collapse
  the six repeated `check` lambda scaffolds into one helper, rename
  `advance_one` to `advance_component`, refresh the pragma-region comment to
  mention `+=`, add a rationale comment to the `advance_iterator` pragma pair,
  share the cast-and-`+=` shape, scenario title says "zip view". Laudse
  optional `has_iterator_subtraction` shrink skipped (the precise trait names
  the capability). The earlier `benchmarks/nest.cpp:337` "pre-existing" notes
  in Tasks 16, 24, 26, 27, 28, 30 and 31 are corrected in place. GitHub
  Actions, GitLab CI and MSVC are unverified locally; the plan filter
  `[extension]` still matches no tests (recorded under Task 32).
- Advisory: Laudse noted the trait, alias, clamp and `advance_one` helper are
  each the smallest form that meets the plan and the zero-warning C++11
  constraints; net -0 lines possible.

---

## Task 32: Final regression and cleanup pass

- [x] Priority: P0 before merging the full fix set
- [x] Area: entire repo
- [x] Preconditions: every other task

### Description

Final sweep before merging. Confirms no accidental regressions, no
C++11 violations in the header, no stale documentation, and no
benchmark regressions on the cheap path.

### Steps

1. Run `[VBASE]` end-to-end.
2. Run focused filters: `[temporaries]`, `[iterator_category]`,
   `[algorithms]`, `[input]`, `[proxy]`, `[traits]`, `[constraints]`,
   `[extension]`.
3. Run the C++11 smoke target: `ctest --test-dir build -R Cxx11Smoke`.
4. Grep `include/zip_view.hpp` for forbidden C++14+ constructs:
   - `std::index_sequence`
   - `std::void_t`
   - `std::conjunction`
   - `if constexpr`
   - `auto` parameter names in lambdas (generic lambdas)
   - `auto` return type without a trailing return type ANYWHERE in the
     header (plain `auto` return deduction is C++14; there is no
     "private impl" exemption)
   - variable templates
   - alias templates that depend on C++14+ library features
5. Grep `examples/` and `README.md` for `gst::detail::`. Should be
   zero matches.
6. Run benchmarks: configure Release with
   `-DZIP_VIEW_BUILD_BENCHMARKS=ON -DZIP_VIEW_BUILD_TESTS=OFF`, build
   and run. Compare against the baseline captured before Task 6.
   Cheap path benchmarks (all-vector zips) must not regress by more
   than 10%. Sentinel path benchmarks (zips involving `list`,
   `forward_list`) may regress more; investigate if they regress by
   more than 30%.
7. Verify the `INDICES` decision from Task 2 is consistently applied:
   either the member is gone everywhere, or the out-of-class
   definition is present and the smoke target links.
8. Run `clang-format` target (if available).
9. Spot-check README: each claim has a corresponding test.

### Validation

- All builds green.
- All test filters pass.
- Benchmark gate satisfied.
- No grep matches for forbidden C++14+ constructs in
  `include/zip_view.hpp` or `examples/`.
- No grep matches for `gst::detail::` in `examples/` or `README.md`.

### Notes (added during Task 33 planning)

- Step 2's `[extension]` filter matches no test: no test in `tests/` carries
  that tag. Report it as "No tests ran" rather than adding tests for it.
- Step 6's "baseline captured before Task 6" was never stored as an
  artifact; reconstruct it from commit `3b0c532` (the parent of the Phase 6
  commit) by building the benchmark translation units from that tree and
  comparing `gst`/`std` ratios, since absolute numbers drift between runs.
- `benchmarks/nest.cpp:337` stopped being a "pre-existing" failure once
  Task 33 fixed the root cause: the benchmark target now builds fully.

### Completion

- Validation (run at HEAD `b0a9c57`, after Task 33):
  - Step 1 `[VBASE]`: configure rc=0; build of `ZipViewTests`,
    `ZipViewExamples`, `ZipViewCxx11Smoke` rc=0; `ctest` 2/2;
    `./build/tests/ZipViewTests` 935 assertions in 139 test cases (was
    871/133 before Task 33); smoke and examples exit 0.
  - Step 2 filters: `[temporaries]` 28 assertions/10 cases,
    `[iterator_category]` 65/9, `[algorithms]` 213/47, `[input]` 23/1,
    `[proxy]` 36/1, `[traits]` 69/9, `[constraints]` 3/1 — all pass;
    `[extension]` "No tests ran" (see the Notes above).
  - Step 3 `ctest --test-dir build -R Cxx11Smoke` 1/1 passed.
  - Step 4 every Step 4 grep 0 in `include/zip_view.hpp` and in
    `examples/`; the only C++14+ `std::*_t` alias uses are
    `std::common_reference_t` (lines 1276, 1290, 1304) inside the
    C++23-only guard (`__cplusplus > 202002L || (defined(_MSVC_LANG) &&
    _MSVC_LANG > 202002L)`, line 1264); `std::size_t` and
    `std::ptrdiff_t` are C++11 and stay. No plain-`auto` return type: every
    `auto` member function has a trailing return; the other `auto` uses
    are two C++11 locals (`auto it = end();`, lines 1154 and 1161) and the
    `static constexpr auto INDICES` variable (line 681), none of them
    C++14-only; `/usr/bin/c++ -std=c++11 -Wall -Wextra -Werror -Iinclude
    -fsyntax-only examples/example.cpp` rc=0.
  - Step 5 `grep -rn 'gst::detail::' examples/ README.md` → 0 matches.
  - Step 6 Release configure with `-DZIP_VIEW_BUILD_BENCHMARKS=ON
    -DZIP_VIEW_BUILD_TESTS=OFF` rc=0; `--target ZipViewBenchmark` build
    rc=0, 0 errors; full run rc=0. Baseline rebuilt from `3b0c532`
    (`git archive` of `include/` + `benchmarks/`, standalone `-O3
    -DNDEBUG`, same Google Benchmark v1.9.1 libs; baseline binary
    `t32_base_bin2`, head binary
    `<scratch>/t32_bench/benchmarks/ZipViewBenchmark`). Comparison: two
    interleaved rounds of the two binaries, each full-suite with
    `--benchmark_min_time=0.2s --benchmark_repetitions=3
    --benchmark_format=json --benchmark_out=...`, artifacts
    `t32_final_{b,h}{1,2}.json` in the scratch directory. Ratios are the
    gate because Task 31 changed the accumulator types in `loop.cpp`,
    `nest.cpp` and `temp.cpp`, so cross-tree absolute times are
    confounded. Cheap path (nine benchmarks: `ZipConstruction`,
    `ZipConstruction4Containers`, `ZipIterate`, `ZipIterate4Ranges`,
    `ZipIteratorIncrement`, `ZipIteratorRandomAccess`, `ZipWithFind`,
    `ZipWithSort`, `ZipWithTemporaries`): no `gst`/`std` ratio moves
    more than ~5 % on the round averages, worst single-run pairing
    +8.4 % (`ZipIteratorIncrement`), all inside the 10 % gate (ratios
    baseline 0.77–1.08, head 0.82–1.01); the only absolute `gst` moves
    above 10 % are
    `ZipWithFind` +24 % and `ZipWithSort` +13 %, matched by their `std`
    controls (+25 %, +21 %); all others ≤5 % — inside the 10 % gate.
    Nested path (`iota_view` zips): ratios hold or improve
    (`NestedZipIterate2x2` 1.50–1.54 → 1.01, `2x2x2` 1.04–1.07 → 1.03,
    `DeepNestedZipIterate` 1.07 → 0.94–0.96, `NestedZipTransform`
    1.02 → 0.99–1.02). Three nested benchmarks are excluded from the
    ratio gate: `std` is dead-code-eliminated to 0.24 ns in the head
    binary while `gst` loops, giving ratios of ≈54000x
    (`BM_StdNestedZipAccumulate`, `gst` 0.24 ns → 13 µs), ≈50000x
    (`BM_StdNestedZipForEach`, 0.24 ns → 12 µs) and ≈18700x
    (`BM_StdNestedZipFindIf`, `gst` 24 µs → 4.5 µs). No benchmark uses
    `std::list` or `std::forward_list` (grep 0), so the plan's
    sentinel-path 30 % clause has no benchmarks to apply to.
  - Step 7 `INDICES` remains a single in-class member (`static constexpr
    auto INDICES = detail::make_index_sequence<...>{}`, line 681) with no
    out-of-class definition; the Task 2 audit trigger (a link failure on
    the C++11 smoke target) never fired and that target links and runs,
    so the in-class form is the final state.
  - Step 8 the `clang-format` target was not run (it resolves through
    `find_program` to the PATH clang-format, which disagrees with the
    pinned 18.1.8 and would rewrite 12 files); the pinned 18.1.8
    `--dry-run --Werror --style=file` reports 0 failures across all
    tracked `*.cpp`/`*.hpp`.
  - Step 9 every README claim maps to a test: input-only support
    (README line 15) → `tests/input.cpp`; zero-argument `views::zip()` →
    `tests/empty.cpp`; `operator bool` → `tests/edge.cpp`; `vector<bool>`
    value_type/reference → `tests/proxy.cpp`, `tests/algo.cpp`,
    `tests/cxx11_smoke.cpp`; `back()`/`front()` → `tests/base.cpp`,
    `tests/edge.cpp`, `tests/input.cpp`, `tests/temp.cpp`; `size()` →
    `tests/size.cpp`; `operator[]` → `tests/edge.cpp`; weakest-category
    and cheap-end traits → `tests/traits.cpp`; shortest-range stopping →
    `tests/size.cpp`, `tests/temp.cpp`; `std::sort`/`ranges::sort` →
    `tests/algo.cpp`; the C++11 smoke lives in `tests/cxx11_smoke.cpp`.
- Review: Laudse round 2 `Minimal. Ship.`; C++ gate skipped for the
  docs-only record; Clean Code `APPROVED`; QA round 1
  `CHANGES_REQUESTED` (Step 6 benchmark record not reproducible from the
  artifacts) → Step 6 restated from `t32_final_{b,h}{1,2}.json` → round 2
  `APPROVED`.
- Fix-forward from the whole-branch final verification (no test or
  behaviour change; verified at the same HEAD plus these edits):
  `CMakeLists.txt` now includes `ZipViewCxx11Smoke` in the sanitizer
  target list (the `sanitizers` CI job built it uninstrumented);
  `tests/CMakeLists.txt` holds the C++11 smoke target to
  `${PROJECT_COMPILE_OPTIONS}` with a comment; `tests/cxx11_smoke.cpp`
  drops the redundant `static_cast<bool>` in `SMOKE_CHECK` (GCC
  `-Werror=useless-cast`) and uses `std::array<int, 2> const` for the two
  expected values (Clang 23 `-Wunsafe-buffer-usage`); `AGENTS.md` and
  `.github/copilot-instructions.md` pass `-DZIP_VIEW_BUILD_BENCHMARKS=ON`
  for benchmark builds, stale since Task 24. Verified: build rc=0,
  `ctest` 2/2, 935 assertions / 139 cases, smoke and examples exit 0; GCC
  15 scratch configure compiles the smoke target with `-Werror` and 0
  warnings; sanitizer scratch configure puts `-fsanitize=address,undefined`
  into the smoke target's compile flags and link line; pinned
  clang-format 18.1.8 dry run 0 failures; `git diff --check` clean.
- Final verification gates (whole branch vs merge-base, run after the
  fix-forward): C++ gate `APPROVED` (category predicates consistent,
  gating agreement across nested and single-range zips, no test assertion
  drifted from its name); Clean Code round 1 `CHANGES_REQUESTED` (the two
  sanitizer/smoke Highs above) → fixed → round 2 `APPROVED`; QA
  `APPROVED` (independently reproduced the docs, sanitizer and
  warning-flag fixes); Laudse round 2 `Minimal. Ship.` after two of its
  round-1 "unused helper" findings were withdrawn with grep evidence
  (`has_size` pinned by `tests/size.cpp`, `is_at_least_input` by
  `tests/traits.cpp`).
- Accepted notes: follow-ups recorded from this pass — the `clang-format`
  CMake target stays unpinned (Task 29); three nested benchmarks are
  fragile to dead-code elimination (`NestedZipAccumulate`, `ForEach`,
  `FindIf`, excluded from the ratio gate in Step 6); no benchmark uses
  `std::list` or `std::forward_list`, so the plan's sentinel-path clause
  is untested by benchmarks; `[extension]` and the baseline reconstruction
  are in the Notes above; `INDICES` is covered by Step 7; benchmark drift
  and the MSVC/CI limits are in Task 33's accepted notes. Follow-ups from
  the final verification: `empty()` and `operator bool()` are the only
  const accessors not gated on `const_iterable` (Task 17); `advance_one`
  and `advance_iterator` duplicate the cast-and-`+=` shape, and the
  `-Wunsafe-buffer-usage` pragma block repeats three times in the header;
  the smoke comment about a non-random-access `end()` being O(n) is stale
  after Task 33; `include/zip_view.hpp:721` cites a plan ID; the root
  warning-flag switch does not match `AppleClang`, so local default builds
  see no warnings; commits `61337d8`/`a0ecd57` (ARM runner labels, armhf
  removal) are undocumented in the plan; dead `packaging_maintainer_mode`
  matrix axis in CodeQL; unread `CLANG_TIDY_VERSION` env; one stale
  `copilot-instructions.md` line about a benchmark reporter; the
  auto-format workflow's `h,cpp,hpp` extensions differ from the
  pre-commit hook's `\.(cpp|hpp)$`.
