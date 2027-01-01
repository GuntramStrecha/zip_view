// This is free and unencumbered software released into the public domain.
//
// Anyone is free to copy, modify, publish, use, compile, sell, or
// distribute this software, either in source code form or as a compiled
// binary, for any purpose, commercial or non-commercial, and by any
// means.
//
// In jurisdictions that recognize copyright laws, the author or authors
// of this software dedicate any and all copyright interest in the
// software to the public domain. We make this dedication for the benefit
// of the public at large and to the detriment of our heirs and
// successors. We intend this dedication to be an overt act of
// relinquishment in perpetuity of all present and future rights to this
// software under copyright law.
//
// THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND,
// EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF
// MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT.
// IN NO EVENT SHALL THE AUTHORS BE LIABLE FOR ANY CLAIM, DAMAGES OR
// OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE,
// ARISING FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR
// OTHER DEALINGS IN THE SOFTWARE.
//
// For more information, please refer to <https://unlicense.org>

#ifndef GST_ZIP_VIEW_HPP
#define GST_ZIP_VIEW_HPP

#include <algorithm>
#include <cstddef>
#include <initializer_list>
#include <iterator>
#include <tuple>
#include <type_traits>
#include <utility>

namespace gst
{
namespace detail
{
template <std::size_t... Is>
struct index_sequence
{};

template <std::size_t N, std::size_t... Is>
struct make_index_sequence : make_index_sequence<N - 1, N - 1, Is...>
{
  using type = typename make_index_sequence<N - 1, N - 1, Is...>::type;
};

template <std::size_t... Is>
struct make_index_sequence<0, Is...> : index_sequence<Is...>
{
  using type = index_sequence<Is...>;
};

template <typename...>
struct make_void
{
  using type = void;
};
template <typename... Ts>
using void_t = typename make_void<Ts...>::type;

template <bool...>
struct bool_pack
{};
template <bool... Bs>
struct all_true : std::is_same<bool_pack<true, Bs...>, bool_pack<Bs..., true>>
{};

template <typename T, typename = void>
struct has_begin_end : std::false_type
{};
template <typename T>
struct has_begin_end<
  T,
  void_t<decltype(std::begin(std::declval<T&>())), decltype(std::end(std::declval<T&>()))>>
  : std::true_type
{};

template <typename T, typename = void>
struct has_const_begin_end : std::false_type
{};
template <typename T>
struct has_const_begin_end<T,
                           void_t<decltype(std::begin(std::declval<T const&>())),
                                  decltype(std::end(std::declval<T const&>()))>> : std::true_type
{};

template <typename T, typename = void>
struct has_member_size : std::false_type
{};
template <typename T>
struct has_member_size<T, void_t<decltype(std::declval<T const&>().size())>> : std::true_type
{};

template <typename T>
using has_size = has_member_size<T>;

template <typename T>
struct is_c_array : std::is_array<T>
{};

template <typename T, bool = std::is_lvalue_reference<T>::value>
struct is_view_storable_impl;

template <typename T>
struct is_view_storable_impl<T, true> : has_begin_end<typename std::remove_reference<T>::type>
{};
template <typename T>
struct is_view_storable_impl<T, false>
  : std::integral_constant<bool,
                           has_begin_end<typename std::decay<T>::type>::value &&
                             std::is_move_constructible<typename std::decay<T>::type>::value>
{};

template <typename T>
struct is_view_storable : is_view_storable_impl<T>
{};

template <typename Category, typename Target>
struct is_at_least_category
{
  static constexpr bool value = std::is_convertible<Category, Target>::value;
};
template <typename Category>
struct is_at_least_input : is_at_least_category<Category, std::input_iterator_tag>
{};
template <typename Category>
struct is_at_least_forward : is_at_least_category<Category, std::forward_iterator_tag>
{};
template <typename Category>
struct is_at_least_bidirectional : is_at_least_category<Category, std::bidirectional_iterator_tag>
{};
template <typename Category>
struct is_at_least_random_access : is_at_least_category<Category, std::random_access_iterator_tag>
{};

// C++20's ITER_CONCEPT rule picks an iterator's category from its
// `iterator_concept` member when present, falling back to
// `std::iterator_traits<Iter>::iterator_category` otherwise. The member is
// probed on `Iter` itself because neither libc++ nor libstdc++ exposes
// `iterator_concept` through `iterator_traits`. Known limitation: a user
// `std::iterator_traits` specialization that declares `iterator_concept` while
// the iterator type itself does not is not seen.
template <typename Iter, typename = void>
struct iterator_category_of
{
  using type = typename std::iterator_traits<Iter>::iterator_category;
};
template <typename Iter>
struct iterator_category_of<Iter, void_t<typename Iter::iterator_concept>>
{
  using type = typename Iter::iterator_concept;
};

template <typename Iter>
using iterator_category_of_t = typename iterator_category_of<Iter>::type;

template <typename... Iters>
struct zip_iterator_category_impl;
template <typename Iter>
struct zip_iterator_category_impl<Iter>
{
private:
  using iter_category = iterator_category_of_t<Iter>;

public:
  // Clamp so std::contiguous_iterator_tag never leaks through the single-range
  // form: the multi-range fold below only ever emits the four standard tags.
  using type = typename std::conditional<is_at_least_random_access<iter_category>::value,
                                         std::random_access_iterator_tag,
                                         iter_category>::type;
};
template <typename Iter, typename... Rest>
struct zip_iterator_category_impl<Iter, Rest...>
{
private:
  using iter_category = iterator_category_of_t<Iter>;
  using rest_category = typename zip_iterator_category_impl<Rest...>::type;

  static constexpr bool iter_is_random_access = is_at_least_random_access<iter_category>::value;
  static constexpr bool rest_is_random_access = is_at_least_random_access<rest_category>::value;
  static constexpr bool iter_is_bidirectional = is_at_least_bidirectional<iter_category>::value;
  static constexpr bool rest_is_bidirectional = is_at_least_bidirectional<rest_category>::value;
  static constexpr bool iter_is_forward       = is_at_least_forward<iter_category>::value;
  static constexpr bool rest_is_forward       = is_at_least_forward<rest_category>::value;

public:
  using type = typename std::conditional<
    iter_is_random_access && rest_is_random_access,
    std::random_access_iterator_tag,
    typename std::conditional<iter_is_bidirectional && rest_is_bidirectional,
                              std::bidirectional_iterator_tag,
                              typename std::conditional<iter_is_forward && rest_is_forward,
                                                        std::forward_iterator_tag,
                                                        std::input_iterator_tag>::type>::type>::
    type;
};

template <typename... Iters>
using zip_iterator_category = typename zip_iterator_category_impl<Iters...>::type;

template <typename T, std::size_t N>
auto range_size(T const (&)[N]) -> std::size_t
{
  return N;
}

template <typename T>
auto range_size(T const& t) -> decltype(static_cast<std::size_t>(t.size()))
{
  return static_cast<std::size_t>(t.size());
}

template <typename View, typename = void>
struct is_sized_view : std::false_type
{};
template <typename View>
struct is_sized_view<View, void_t<decltype(std::declval<View const&>().get())>>
  : std::integral_constant<
      bool,
      is_c_array<
        typename std::remove_reference<decltype(std::declval<View const&>().get())>::type>::value ||
        has_member_size<
          typename std::remove_reference<decltype(std::declval<View const&>().get())>::type>::value>
{};

template <typename ViewsTuple, typename Seq>
struct all_views_sized_impl;

template <typename ViewsTuple, std::size_t... Is>
struct all_views_sized_impl<ViewsTuple, index_sequence<Is...>>
  : all_true<is_sized_view<typename std::tuple_element<Is, ViewsTuple>::type>::value...>
{};

template <typename ViewsTuple>
struct all_views_sized
  : all_views_sized_impl<ViewsTuple,
                         typename make_index_sequence<std::tuple_size<ViewsTuple>::value>::type>
{};

template <typename View, typename = void>
struct is_common_range : std::false_type
{};
template <typename View>
struct is_common_range<
  View,
  void_t<decltype(std::begin(std::declval<View&>())), decltype(std::end(std::declval<View&>()))>>
  : std::is_same<decltype(std::begin(std::declval<View&>())),
                 decltype(std::end(std::declval<View&>()))>
{};

namespace swap_detail
{
using std::swap;

template <typename T>
auto is_swappable_test(int) -> decltype(swap(std::declval<T>(), std::declval<T>()),
                                        std::true_type{});
template <typename T>
auto is_swappable_test(long) -> std::false_type;

template <typename T>
struct is_swappable : decltype(is_swappable_test<T>(0))
{};
} // namespace swap_detail

template <typename, typename = void>
struct is_swappable_iter : std::false_type
{};
template <typename I>
struct is_swappable_iter<I, void_t<decltype(*std::declval<I&>())>>
  : swap_detail::is_swappable<decltype(*std::declval<I&>())>
{};

template <typename Container>
class ref_view
{
private:
  Container* container_;

public:
  ref_view() noexcept : container_(nullptr) {}
  explicit ref_view(Container& c) noexcept : container_(&c) {}

  ref_view(ref_view const&)     = default;
  ref_view(ref_view&&) noexcept = default;

  // Assignment rebinds the reference (matches std::ranges::ref_view)
  ref_view& operator=(ref_view const& other) noexcept = default;
  ref_view& operator=(ref_view&& other) noexcept      = default;

  Container&       get() noexcept { return *container_; }
  Container const& get() const noexcept { return *container_; }

  template <typename U = Container>
  auto size() const ->
    typename std::enable_if<is_c_array<U>::value || has_member_size<U>::value, std::size_t>::type
  {
    return range_size(*container_);
  }

  auto begin() -> decltype(std::begin(*container_)) { return std::begin(*container_); }
  auto end() -> decltype(std::end(*container_)) { return std::end(*container_); }
  auto begin() const -> decltype(std::begin(*container_)) { return std::begin(*container_); }
  auto end() const -> decltype(std::end(*container_)) { return std::end(*container_); }
};

template <typename Container>
class owning_view
{
private:
  Container container_;

public:
  owning_view() noexcept(std::is_nothrow_default_constructible<Container>::value) : container_() {}
  explicit owning_view(Container&& c) noexcept(std::is_nothrow_move_constructible<Container>::value)
    : container_(std::move(c))
  {}

  owning_view(owning_view const&) = delete;
  owning_view(owning_view&& other) noexcept(std::is_nothrow_move_constructible<Container>::value)
    : container_(std::move(other.container_))
  {}

  // Assignment replaces the owned container
  owning_view& operator=(owning_view const&) = delete;
  owning_view& operator=(owning_view&& other) noexcept(
    std::is_nothrow_move_assignable<Container>::value) = default;

  Container&       get() noexcept { return container_; }
  Container const& get() const noexcept { return container_; }

  template <typename U = Container>
  auto size() const -> typename std::enable_if<has_member_size<U>::value, std::size_t>::type
  {
    return range_size(container_);
  }

  auto begin() -> decltype(std::begin(container_)) { return std::begin(container_); }
  auto end() -> decltype(std::end(container_)) { return std::end(container_); }
  template <typename U = Container>
  auto begin() const -> decltype(std::begin(std::declval<U const&>()))
  {
    return std::begin(container_);
  }
  template <typename U = Container>
  auto end() const -> decltype(std::end(std::declval<U const&>()))
  {
    return std::end(container_);
  }
};

template <typename T>
struct view_type
{
  using type = typename std::conditional<std::is_lvalue_reference<T>::value,
                                         ref_view<typename std::remove_reference<T>::type>,
                                         owning_view<typename std::decay<T>::type>>::type;
};

template <typename T>
using view_t = typename view_type<T>::type;

template <typename IterTuple, typename Seq>
struct zip_iter_category_impl;

template <typename IterTuple, std::size_t... Is>
struct zip_iter_category_impl<IterTuple, index_sequence<Is...>>
{
  using type = zip_iterator_category<typename std::tuple_element<Is, IterTuple>::type...>;
};

template <typename IterTuple>
using zip_iter_category = typename zip_iter_category_impl<
  IterTuple,
  typename make_index_sequence<std::tuple_size<IterTuple>::value>::type>::type;

template <typename IterTuple, typename Seq>
struct zip_iter_value_type_impl;

template <typename IterTuple, std::size_t... Is>
struct zip_iter_value_type_impl<IterTuple, index_sequence<Is...>>
{
  using type = std::tuple<
    typename std::iterator_traits<typename std::tuple_element<Is, IterTuple>::type>::value_type...>;
};

template <typename IterTuple>
using zip_iter_value_type = typename zip_iter_value_type_impl<
  IterTuple,
  typename make_index_sequence<std::tuple_size<IterTuple>::value>::type>::type;

template <typename RefsTuple, typename Source, typename Seq>
struct zip_reference_assignable_impl;

template <typename RefsTuple, typename Source, std::size_t... Is>
struct zip_reference_assignable_impl<RefsTuple, Source, index_sequence<Is...>>
  : all_true<std::is_assignable<
      typename std::add_lvalue_reference<typename std::tuple_element<Is, RefsTuple>::type>::type,
      decltype(std::get<Is>(std::declval<Source>()))>::value...>
{};

template <typename RefsTuple, typename Source>
struct zip_reference_assignable
  : zip_reference_assignable_impl<
      RefsTuple,
      Source,
      typename make_index_sequence<std::tuple_size<RefsTuple>::value>::type>
{};

template <bool SameArity, typename RefsTuple, typename Source>
struct zip_reference_assignable_if : std::false_type
{};

template <typename RefsTuple, typename Source>
struct zip_reference_assignable_if<true, RefsTuple, Source>
  : zip_reference_assignable<RefsTuple, Source>
{};

// Proxy reference returned by zip iterators. Publicly inherits std::tuple so
// std::get<N>(*it) keeps working and value conversion stays implicit. The
// assignment operators make assigning through a prvalue proxy portable for
// algorithms such as std::sort.
template <typename... Refs>
class zip_reference : public std::tuple<Refs...>
{
private:
  using base_type = std::tuple<Refs...>;

  // Write through a non-const view: a const tuple yields
  // const vector<bool>::reference&, whose assignment is non-const before C++23.
  // Safe because operator* returns a temporary proxy, never a truly const object.
  template <typename OtherTuple, std::size_t... Is>
  auto assign_from(OtherTuple&& other, index_sequence<Is...>) const -> void
  {
    zip_reference& self = const_cast<zip_reference&>(*this);
    static_cast<void>(std::initializer_list<int>{
      (std::get<Is>(self) = std::get<Is>(std::forward<OtherTuple>(other)), 0)...});
  }

  template <std::size_t... Is>
  static auto swap_impl(zip_reference& a, zip_reference& b, index_sequence<Is...>) -> void
  {
    using std::swap;
    static_cast<void>(std::initializer_list<int>{(swap(std::get<Is>(a), std::get<Is>(b)), 0)...});
  }

public:
  using std::tuple<Refs...>::tuple;

  // Copy/move assignments are implicit and deleted through the tuple base when
  // a component is not assignable (for example const references).

  // Non-const overloads keep the natural zip_reference& return so
  // assignable_from<zip_reference&, ...> holds; bodies delegate to const.
  template <typename... UTypes,
            typename std::enable_if<
              detail::zip_reference_assignable_if<sizeof...(UTypes) == sizeof...(Refs),
                                                  base_type,
                                                  std::tuple<UTypes...> const&>::value,
              int>::type = 0>
  zip_reference& operator=(std::tuple<UTypes...> const& value)
  {
    static_cast<const zip_reference&>(*this) = value;
    return *this;
  }

  template <typename... UTypes,
            typename std::enable_if<
              detail::zip_reference_assignable_if<sizeof...(UTypes) == sizeof...(Refs),
                                                  base_type,
                                                  std::tuple<UTypes...>&&>::value,
              int>::type = 0>
  zip_reference& operator=(std::tuple<UTypes...>&& value)
  {
    static_cast<const zip_reference&>(*this) = std::move(value);
    return *this;
  }

  // Const-qualified assignment still writes through the reference elements.
  // C++23 indirectly_writable assigns via const_cast<const iter_reference_t<Out>&&>(*o).
  template <typename... UTypes,
            typename std::enable_if<
              detail::zip_reference_assignable_if<sizeof...(UTypes) == sizeof...(Refs),
                                                  base_type,
                                                  std::tuple<UTypes...> const&>::value,
              int>::type = 0>
  const zip_reference& operator=(std::tuple<UTypes...> const& value) const
  {
    assign_from(value, make_index_sequence<sizeof...(Refs)>{});
    return *this;
  }

  template <typename... UTypes,
            typename std::enable_if<
              detail::zip_reference_assignable_if<sizeof...(UTypes) == sizeof...(Refs),
                                                  base_type,
                                                  std::tuple<UTypes...>&&>::value,
              int>::type = 0>
  const zip_reference& operator=(std::tuple<UTypes...>&& value) const
  {
    assign_from(std::move(value), make_index_sequence<sizeof...(Refs)>{});
    return *this;
  }

  friend auto swap(zip_reference a, zip_reference b) -> void
  {
    swap_impl(a, b, make_index_sequence<sizeof...(Refs)>{});
  }
};

template <typename IterTuple, typename Seq>
struct zip_iter_reference_impl;

template <typename IterTuple, std::size_t... Is>
struct zip_iter_reference_impl<IterTuple, index_sequence<Is...>>
{
  using type =
    zip_reference<decltype(*std::declval<typename std::tuple_element<Is, IterTuple>::type&>())...>;
};

template <typename IterTuple>
using zip_iter_reference = typename zip_iter_reference_impl<
  IterTuple,
  typename make_index_sequence<std::tuple_size<IterTuple>::value>::type>::type;

template <typename Iter,
          bool IsLvalue = std::is_lvalue_reference<decltype(*std::declval<Iter const&>())>::value>
struct zip_iter_move_element
{
  using type = typename std::decay<decltype(*std::declval<Iter const&>())>::type;
  static auto move(Iter const& it) -> type { return *it; }
};

template <typename Iter>
struct zip_iter_move_element<Iter, true>
{
  using type = typename std::remove_reference<decltype(*std::declval<Iter const&>())>::type&&;
  static auto move(Iter const& it) -> type { return std::move(*it); }
};

template <typename IterTuple, typename Seq>
struct zip_iter_move_type_impl;

template <typename IterTuple, std::size_t... Is>
struct zip_iter_move_type_impl<IterTuple, index_sequence<Is...>>
{
  using type = std::tuple<
    typename zip_iter_move_element<typename std::tuple_element<Is, IterTuple>::type>::type...>;
};

template <typename IterTuple>
using zip_iter_move_type = typename zip_iter_move_type_impl<
  IterTuple,
  typename make_index_sequence<std::tuple_size<IterTuple>::value>::type>::type;

template <typename IterTuple, typename Seq>
struct all_random_access_iters_impl;

template <typename IterTuple, std::size_t... Is>
struct all_random_access_iters_impl<IterTuple, index_sequence<Is...>>
  : all_true<is_at_least_random_access<
      iterator_category_of_t<typename std::tuple_element<Is, IterTuple>::type>>::value...>
{};

template <typename IterTuple>
struct all_random_access_iters
  : all_random_access_iters_impl<
      IterTuple,
      typename make_index_sequence<std::tuple_size<IterTuple>::value>::type>
{};

template <>
struct all_random_access_iters<void> : std::false_type
{};

template <typename IterTuple, typename Seq>
struct all_swappable_iters_impl;

template <typename IterTuple, std::size_t... Is>
struct all_swappable_iters_impl<IterTuple, index_sequence<Is...>>
  : all_true<is_swappable_iter<typename std::tuple_element<Is, IterTuple>::type>::value...>
{};

template <typename IterTuple>
struct all_swappable_iters
  : all_swappable_iters_impl<IterTuple,
                             typename make_index_sequence<std::tuple_size<IterTuple>::value>::type>
{};

template <typename... Views>
struct zip_use_cheap_end
  : std::integral_constant<bool,
                           all_true<is_at_least_random_access<iterator_category_of_t<
                             decltype(std::begin(std::declval<Views&>()))>>::value...>::value &&
                             all_true<is_common_range<Views>::value...>::value>
{};

// Lazy const-iteration helpers: names a const iterator only when the stored
// view supports const iteration, so mutable-only ranges never instantiate the
// const begin/end path.
template <typename View, bool = has_const_begin_end<View>::value>
struct const_iter_of
{
  using type = void;
};

template <typename View>
struct const_iter_of<View, true>
{
  using type = decltype(std::begin(std::declval<View const&>()));
};

template <bool Valid, typename... Views>
struct const_zip_state
{
  using iterators  = void;
  using references = void;
  using cheap_end  = std::false_type;
};

template <typename... Views>
struct const_zip_state<true, Views...>
{
  using iterators  = std::tuple<typename const_iter_of<Views>::type...>;
  using references = zip_iter_reference<iterators>;
  using cheap_end  = zip_use_cheap_end<typename std::add_const<Views>::type...>;
};

template <typename IterTuple, bool Cheap>
struct end_state;

template <typename IterTuple>
struct end_state<IterTuple, true>
{
  IterTuple cur_;

  end_state() noexcept(std::is_nothrow_default_constructible<IterTuple>::value) = default;
  explicit end_state(IterTuple cur) noexcept(std::is_nothrow_move_constructible<IterTuple>::value)
    : cur_(std::move(cur))
  {}
};

template <typename IterTuple>
struct end_state<IterTuple, false>
{
  IterTuple cur_;
  IterTuple end_;
  bool      is_end_;

  end_state() noexcept(std::is_nothrow_default_constructible<IterTuple>::value)
    : cur_(), end_(), is_end_(false)
  {}
  end_state(IterTuple  cur,
            IterTuple  end,
            bool const is_end) noexcept(std::is_nothrow_move_constructible<IterTuple>::value)
    : cur_(std::move(cur)), end_(std::move(end)), is_end_(is_end)
  {}
};
} // namespace detail

namespace ranges
{
// zip_view provides a view over multiple ranges, iterating over them in lockstep.
//
// end() is O(1) for random-access common ranges. For other ranges, end()
// returns a sentinel-style iterator that does not traverse the input.
//
// Const-correctness note:
// This view provides shallow constness, matching std::ranges::zip_view behavior.
// A const zip_view can still modify elements if the underlying containers are non-const,
// because references to elements are preserved. The constness applies to the view
// structure itself (cannot rebind containers), not to the referenced elements.
template <typename... Containers>
class zip_view
{
public:
  static constexpr auto INDICES = detail::make_index_sequence<sizeof...(Containers)>{};

private:
  using storage_tuple = std::tuple<detail::view_t<Containers>...>;

  template <typename T>
  using view_ref = detail::view_t<T>&;

  template <typename T>
  using iter_t = decltype(std::declval<view_ref<T>>().begin());

  using iterators_mut = std::tuple<iter_t<Containers>...>;

  static constexpr bool const_iterable =
    detail::all_true<detail::has_const_begin_end<detail::view_t<Containers>>::value...>::value;

  using const_state = detail::const_zip_state<const_iterable, detail::view_t<Containers>...>;

  using iterators_const  = typename const_state::iterators;
  using const_references = typename const_state::references;
  using const_cheap_tag  = typename const_state::cheap_end;

  storage_tuple views_;

  using references = detail::zip_iter_reference<iterators_mut>;

  using mutable_cheap_tag = detail::zip_use_cheap_end<detail::view_t<Containers>...>;

  // Strategy documentation for basic_iterator:
  // - Cheap path (all component iterators random-access AND all views common):
  //   end() is pre-clipped to the shortest length, operator- is available, and
  //   equality is tuple equality.
  // - Sentinel path (everything else): end() stores the component end tuples
  //   without traversing the ranges, so end() is O(1) for any range. This backport
  //   assumes each view's end() is convertible to its iterator type; ranges with a
  //   distinct sentinel type are not supported. The sentinel path provides no
  //   operator-. Random-access operators other than operator- remain enabled via
  //   iter_category even on the sentinel path. Sentinel decrement requires a
  //   non-end iterator: --end() is forbidden because per-component end()-1 is
  //   wrong for unequal lengths.
  // - back() requires the cheap path (Task 14, D6).
  template <typename IterTuple, bool Cheap>
  class basic_iterator
  {
  public:
    using iter_category     = detail::zip_iter_category<IterTuple>;
    using iterator_category = iter_category;
    using value_type        = detail::zip_iter_value_type<IterTuple>;
    using size_type         = std::size_t;
    using difference_type   = std::ptrdiff_t;
    using pointer           = void;
    using reference         = detail::zip_iter_reference<IterTuple>;

  private:
    using state_type     = detail::end_state<IterTuple, Cheap>;
    using iter_move_type = detail::zip_iter_move_type<IterTuple>;

    state_type state_;

    static constexpr bool is_bidirectional =
      detail::is_at_least_bidirectional<iter_category>::value;
    static constexpr bool is_random_access =
      detail::is_at_least_random_access<iter_category>::value;

// Suppresses Clang 23/libc++ -Wunsafe-buffer-usage warnings on iterator ++/--
// in the hot loop; revisit if these operations change.
#if defined(__clang__)
#if __has_warning("-Wunsafe-buffer-usage")
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wunsafe-buffer-usage"
#endif
#endif

    template <std::size_t... Is>
    auto increment(detail::index_sequence<Is...>) -> void
    {
      static_cast<void>(std::initializer_list<int>{(++std::get<Is>(state_.cur_), 0)...});
    }

    template <std::size_t... Is>
    auto decrement(detail::index_sequence<Is...>) -> void
    {
      static_cast<void>(std::initializer_list<int>{(--std::get<Is>(state_.cur_), 0)...});
    }

    template <typename Iter>
    static auto advance_one(Iter& it, difference_type const n) -> void
    {
      it += static_cast<typename std::iterator_traits<Iter>::difference_type>(n);
    }

    template <std::size_t... Is>
    auto advance_by(difference_type const n, detail::index_sequence<Is...>) -> void
    {
      static_cast<void>(
        std::initializer_list<int>{(advance_one(std::get<Is>(state_.cur_), n), 0)...});
    }

#if defined(__clang__)
#if __has_warning("-Wunsafe-buffer-usage")
#pragma clang diagnostic pop
#endif
#endif

    template <std::size_t... Is>
    auto dereference(detail::index_sequence<Is...>) -> reference
    {
      return reference(*std::get<Is>(state_.cur_)...);
    }

    template <std::size_t... Is>
    auto dereference(detail::index_sequence<Is...>) const -> reference
    {
      return reference(*std::get<Is>(state_.cur_)...);
    }

    template <std::size_t... Is>
    static auto any_equal(IterTuple const& lhs,
                          IterTuple const& rhs,
                          detail::index_sequence<Is...>) -> bool
    {
      bool result = false;
      static_cast<void>(std::initializer_list<int>{
        (result = result || (std::get<Is>(lhs) == std::get<Is>(rhs)), 0)...});
      return result;
    }

    auto equals(basic_iterator const& other, std::true_type) const -> bool
    {
      return state_.cur_ == other.state_.cur_;
    }

    auto equals(basic_iterator const& other, std::false_type) const -> bool
    {
      // Two non-end iterators compare equal iff their cur_ tuples are equal.
      // A non-end iterator and an end iterator compare equal iff ANY component
      // of cur_ equals the corresponding stored end_ entry ("stop at shortest").
      // Two end iterators compare equal. For input-only zips (sentinel path),
      // this comparison between two non-end iterators is only valid when they
      // refer to the same physical position, matching the single-pass
      // input-iterator contract.
      if (state_.is_end_ && other.state_.is_end_) { return true; }
      if (state_.is_end_ != other.state_.is_end_)
      {
        basic_iterator const& live = state_.is_end_ ? other : *this;
        basic_iterator const& last = state_.is_end_ ? *this : other;
        return any_equal(live.state_.cur_,
                         last.state_.end_,
                         detail::make_index_sequence<std::tuple_size<IterTuple>::value>{});
      }
      return state_.cur_ == other.state_.cur_;
    }

  public:
    basic_iterator() noexcept(std::is_nothrow_default_constructible<state_type>::value) = default;

    template <bool C = Cheap, typename std::enable_if<C, int>::type = 0>
    explicit basic_iterator(IterTuple cur) noexcept(
      std::is_nothrow_move_constructible<IterTuple>::value)
      : state_(std::move(cur))
    {}

    template <bool C = Cheap, typename std::enable_if<!C, int>::type = 0>
    basic_iterator(IterTuple cur,
                   IterTuple end,
                   bool const is_end) noexcept(std::is_nothrow_move_constructible<IterTuple>::value)
      : state_(std::move(cur), std::move(end), is_end)
    {}

    auto operator++() -> basic_iterator&
    {
      increment(INDICES);
      return *this;
    }

    auto operator++(int) -> basic_iterator
    {
      basic_iterator tmp = *this;
      increment(INDICES);
      return tmp;
    }

    auto operator*() noexcept(noexcept(dereference(INDICES))) -> reference
    {
      return dereference(INDICES);
    }
    auto operator*() const noexcept(noexcept(dereference(INDICES))) -> reference
    {
      return dereference(INDICES);
    }

    auto operator==(basic_iterator const& other) const -> bool
    {
      return equals(other, std::integral_constant<bool, Cheap>{});
    }
    auto operator!=(basic_iterator const& other) const -> bool { return !(*this == other); }

    // In the sentinel path, decrement requires a non-end iterator: --end() is
    // forbidden because per-component end()-1 is wrong for unequal lengths.
    template <bool B = is_bidirectional, typename std::enable_if<B, int>::type = 0>
    auto operator--() -> basic_iterator&
    {
      decrement(INDICES);
      return *this;
    }

    template <bool B = is_bidirectional, typename std::enable_if<B, int>::type = 0>
    auto operator--(int) -> basic_iterator
    {
      basic_iterator tmp = *this;
      decrement(INDICES);
      return tmp;
    }

    template <bool B = is_random_access, typename std::enable_if<B, int>::type = 0>
    auto operator+=(difference_type const n) -> basic_iterator&
    {
      advance_by(n, INDICES);
      return *this;
    }

    template <bool B = is_random_access, typename std::enable_if<B, int>::type = 0>
    auto operator-=(difference_type const n) -> basic_iterator&
    {
      advance_by(-n, INDICES);
      return *this;
    }

    template <bool B = is_random_access, typename std::enable_if<B, int>::type = 0>
    auto operator+(difference_type const n) const -> basic_iterator
    {
      basic_iterator tmp  = *this;
      tmp                += n;
      return tmp;
    }

    template <bool B = is_random_access, typename std::enable_if<B, int>::type = 0>
    auto operator-(difference_type const n) const -> basic_iterator
    {
      basic_iterator tmp  = *this;
      tmp                -= n;
      return tmp;
    }

    // The sentinel path has no operator- at all: all-random-access plus
    // all-common is exactly the cheap condition, so it can never hold here.
    template <bool B = Cheap && is_random_access, typename std::enable_if<B, int>::type = 0>
    auto operator-(basic_iterator const& other) const -> difference_type
    {
      return std::get<0>(state_.cur_) - std::get<0>(other.state_.cur_);
    }

    template <bool B = is_random_access, typename std::enable_if<B, int>::type = 0>
    auto operator[](difference_type const n) const -> reference
    {
      basic_iterator tmp  = *this;
      tmp                += n;
      return *tmp;
    }

    template <bool B = is_random_access, typename std::enable_if<B, int>::type = 0>
    auto operator<(basic_iterator const& other) const -> bool
    {
      return std::get<0>(state_.cur_) < std::get<0>(other.state_.cur_);
    }

    template <bool B = is_random_access, typename std::enable_if<B, int>::type = 0>
    auto operator>(basic_iterator const& other) const -> bool
    {
      return other < *this;
    }

    template <bool B = is_random_access, typename std::enable_if<B, int>::type = 0>
    auto operator<=(basic_iterator const& other) const -> bool
    {
      return !(other < *this);
    }

    template <bool B = is_random_access, typename std::enable_if<B, int>::type = 0>
    auto operator>=(basic_iterator const& other) const -> bool
    {
      return !(*this < other);
    }

    template <bool B = is_random_access, typename std::enable_if<B, int>::type = 0>
    friend auto operator+(difference_type const n, basic_iterator const& it) -> basic_iterator
    {
      return it + n;
    }

    template <typename I                                                                = IterTuple,
              typename std::enable_if<detail::all_swappable_iters<I>::value, int>::type = 0>
    friend auto iter_swap(basic_iterator const& lhs, basic_iterator const& rhs) -> void
    {
      iter_swap_impl(lhs, rhs, INDICES);
    }

    friend auto iter_move(basic_iterator const& it) -> iter_move_type
    {
      return iter_move_impl(it, detail::make_index_sequence<std::tuple_size<IterTuple>::value>{});
    }

  private:
    template <std::size_t... Is>
    static auto iter_swap_impl(basic_iterator const& lhs,
                               basic_iterator const& rhs,
                               detail::index_sequence<Is...>) -> void
    {
      using std::iter_swap;
      static_cast<void>(std::initializer_list<int>{
        (iter_swap(std::get<Is>(lhs.state_.cur_), std::get<Is>(rhs.state_.cur_)), 0)...});
    }

    template <std::size_t... Is>
    static auto iter_move_impl(basic_iterator const& it,
                               detail::index_sequence<Is...>) -> iter_move_type
    {
      return iter_move_type(
        detail::zip_iter_move_element<typename std::tuple_element<Is, IterTuple>::type>::move(
          std::get<Is>(it.state_.cur_))...);
    }
  };

  using const_itr = basic_iterator<iterators_const, const_cheap_tag::value>;

public:
  using iterator = basic_iterator<iterators_mut, mutable_cheap_tag::value>;
  template <bool B = const_iterable, typename std::enable_if<B, int>::type = 0>
  using const_iterator = const_itr;

private:
#if defined(__clang__)
#if __has_warning("-Wunsafe-buffer-usage")
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wunsafe-buffer-usage"
#endif
#endif

  template <typename Iter>
  static auto advance_iterator(Iter it, std::ptrdiff_t const n) -> Iter
  {
    it += static_cast<typename std::iterator_traits<Iter>::difference_type>(n);
    return it;
  }

#if defined(__clang__)
#if __has_warning("-Wunsafe-buffer-usage")
#pragma clang diagnostic pop
#endif
#endif

  template <std::size_t... Is>
  auto begin_impl(detail::index_sequence<Is...>, std::true_type) -> iterator
  {
    return iterator(iterators_mut(std::get<Is>(views_).begin()...));
  }

  template <std::size_t... Is>
  auto begin_impl(detail::index_sequence<Is...>, std::false_type) -> iterator
  {
    return iterator(iterators_mut(std::get<Is>(views_).begin()...),
                    iterators_mut(std::get<Is>(views_).end()...),
                    false);
  }

  template <bool B = const_iterable, typename std::enable_if<B, int>::type = 0, std::size_t... Is>
  auto begin_impl(detail::index_sequence<Is...>, std::true_type) const -> const_itr
  {
    return const_itr(iterators_const(std::get<Is>(views_).begin()...));
  }

  template <bool B = const_iterable, typename std::enable_if<B, int>::type = 0, std::size_t... Is>
  auto begin_impl(detail::index_sequence<Is...>, std::false_type) const -> const_itr
  {
    return const_itr(iterators_const(std::get<Is>(views_).begin()...),
                     iterators_const(std::get<Is>(views_).end()...),
                     false);
  }

  template <std::size_t... Is>
  auto end_impl(detail::index_sequence<Is...>, std::true_type) -> iterator
  {
    std::ptrdiff_t const min_len = std::min(
      {static_cast<std::ptrdiff_t>(std::get<Is>(views_).end() - std::get<Is>(views_).begin())...});
    return iterator(iterators_mut(advance_iterator(std::get<Is>(views_).begin(), min_len)...));
  }

  template <bool B = const_iterable, typename std::enable_if<B, int>::type = 0, std::size_t... Is>
  auto end_impl(detail::index_sequence<Is...>, std::true_type) const -> const_itr
  {
    std::ptrdiff_t const min_len = std::min(
      {static_cast<std::ptrdiff_t>(std::get<Is>(views_).end() - std::get<Is>(views_).begin())...});
    return const_itr(iterators_const(advance_iterator(std::get<Is>(views_).begin(), min_len)...));
  }

  template <std::size_t... Is>
  auto end_impl(detail::index_sequence<Is...>, std::false_type) -> iterator
  {
    iterators_mut ends(std::get<Is>(views_).end()...);
    iterators_mut cur = ends;
    return iterator(std::move(cur), std::move(ends), true);
  }

  template <bool B = const_iterable, typename std::enable_if<B, int>::type = 0, std::size_t... Is>
  auto end_impl(detail::index_sequence<Is...>, std::false_type) const -> const_itr
  {
    iterators_const ends(std::get<Is>(views_).end()...);
    iterators_const cur = ends;
    return const_itr(std::move(cur), std::move(ends), true);
  }

public:
  template <
    typename... Cs,
    typename std::enable_if<sizeof...(Cs) == sizeof...(Containers) &&
                              detail::all_true<detail::is_view_storable<Cs>::value...>::value,
                            int>::type = 0>
  explicit zip_view(Cs&&... containers) noexcept(
    std::is_nothrow_constructible<storage_tuple, detail::view_t<Cs>...>::value)
    : views_(detail::view_t<Cs>(std::forward<Cs>(containers))...)
  {}

  zip_view(zip_view const&)            = default;
  zip_view(zip_view&&)                 = default;
  ~zip_view()                          = default;
  zip_view& operator=(zip_view const&) = default;
  zip_view& operator=(zip_view&&)      = default;

  explicit operator bool() const { return !empty(); }
  template <typename V = iterators_const,
            typename std::enable_if<detail::all_random_access_iters<V>::value, int>::type = 0>
  auto operator[](typename iterator::difference_type const idx) const -> const_references
  {
    return *(begin() + idx);
  }
  template <typename V = iterators_mut,
            typename std::enable_if<detail::all_random_access_iters<V>::value, int>::type = 0>
  auto operator[](typename iterator::difference_type const idx) -> references
  {
    return *(begin() + idx);
  }

  template <bool B = const_iterable, typename std::enable_if<B, int>::type = 0>
  auto begin() const -> const_itr
  {
    return begin_impl(INDICES, const_cheap_tag{});
  }
  auto begin() -> iterator { return begin_impl(INDICES, mutable_cheap_tag{}); }
  template <bool B = const_iterable, typename std::enable_if<B, int>::type = 0>
  auto end() const -> const_itr
  {
    return end_impl(INDICES, const_cheap_tag{});
  }
  auto end() -> iterator { return end_impl(INDICES, mutable_cheap_tag{}); }
  template <typename V                                                            = storage_tuple,
            typename std::enable_if<detail::all_views_sized<V>::value, int>::type = 0>
  auto size() const -> std::size_t
  {
    return size_impl(INDICES);
  }

  auto empty() const -> bool { return empty_impl(INDICES); }

  template <bool B = const_iterable, typename std::enable_if<B, int>::type = 0>
  auto front() const -> const_references
  {
    return *begin();
  }
  auto front() -> references { return *begin(); }

  template <bool B = const_cheap_tag::value, typename std::enable_if<B, int>::type = 0>
  auto back() const -> const_references
  {
    auto it = end();
    --it;
    return *it;
  }
  template <bool B = mutable_cheap_tag::value, typename std::enable_if<B, int>::type = 0>
  auto back() -> references
  {
    auto it = end();
    --it;
    return *it;
  }

private:
  template <std::size_t... Is>
  auto size_impl(detail::index_sequence<Is...>) const -> std::size_t
  {
    return std::min({detail::range_size(std::get<Is>(views_))...});
  }

  template <std::size_t... Is>
  auto empty_impl(detail::index_sequence<Is...>) const -> bool
  {
    bool any_empty = false;
    static_cast<void>(std::initializer_list<int>{
      (any_empty = any_empty || (std::get<Is>(views_).begin() == std::get<Is>(views_).end()),
       0)...});
    return any_empty;
  }
};

class empty_zip_view
{
public:
  using value_type = std::tuple<>;
  using reference  = std::tuple<>;

  class iterator
  {
  public:
    using iterator_category = std::random_access_iterator_tag;
    using value_type        = std::tuple<>;
    using reference         = std::tuple<>;
    using pointer           = void;
    using difference_type   = std::ptrdiff_t;

    auto operator*() const -> reference { return reference{}; }
    auto operator++() -> iterator& { return *this; }
    auto operator++(int) -> iterator { return *this; }
    auto operator--() -> iterator& { return *this; }
    auto operator--(int) -> iterator { return *this; }
    auto operator+=(difference_type) -> iterator& { return *this; }
    auto operator-=(difference_type) -> iterator& { return *this; }
    auto operator+(difference_type) const -> iterator { return *this; }
    auto operator-(difference_type) const -> iterator { return *this; }
    auto operator-(iterator const&) const -> difference_type { return 0; }
    auto operator[](difference_type) const -> reference { return reference{}; }

    friend auto operator+(difference_type, iterator const& it) -> iterator { return it; }
    friend auto operator==(iterator const&, iterator const&) -> bool { return true; }
    friend auto operator!=(iterator const&, iterator const&) -> bool { return false; }
    friend auto operator<(iterator const&, iterator const&) -> bool { return false; }
    friend auto operator>(iterator const&, iterator const&) -> bool { return false; }
    friend auto operator<=(iterator const&, iterator const&) -> bool { return true; }
    friend auto operator>=(iterator const&, iterator const&) -> bool { return true; }
  };

  auto     begin() const -> iterator { return iterator{}; }
  auto     end() const -> iterator { return iterator{}; }
  auto     size() const -> std::size_t { return 0; }
  auto     empty() const -> bool { return true; }
  explicit operator bool() const { return false; }
};

namespace views
{
inline auto zip() -> empty_zip_view { return empty_zip_view(); }

template <
  typename... Containers,
  typename std::enable_if<(sizeof...(Containers) > 0) &&
                            detail::all_true<detail::is_view_storable<Containers>::value...>::value,
                          int>::type = 0>
auto zip(Containers&&... containers) noexcept(noexcept(
  zip_view<Containers&&...>(std::forward<Containers>(containers)...))) -> zip_view<Containers&&...>
{
  return zip_view<Containers&&...>(std::forward<Containers>(containers)...);
}

} // namespace views
} // namespace ranges
} // namespace gst

namespace std
{
template <typename... Refs>
struct tuple_size<gst::detail::zip_reference<Refs...>>
  : std::integral_constant<std::size_t, sizeof...(Refs)>
{};

template <std::size_t I, typename... Refs>
struct tuple_element<I, gst::detail::zip_reference<Refs...>>
{
  using type = typename std::tuple_element<I, std::tuple<Refs...>>::type;
};

// Common reference for proxies, needed by nested zips and
// common_reference_with. Deliberately NOT enabled for C++20: with these
// present, std::indirectly_readable / input_range / ranges::equal reject
// zip_view there (checked on libstdc++ and libc++), so the guard is >,
// not >=. Only C++23+ needs them.
#if __cplusplus > 202002L || (defined(_MSVC_LANG) && _MSVC_LANG > 202002L)
template <typename... Refs,
          typename... UTypes,
          template <typename>
          class TQual,
          template <typename>
          class UQual>
struct basic_common_reference<gst::detail::zip_reference<Refs...>,
                              std::tuple<UTypes...>,
                              TQual,
                              UQual>
{
  using type = std::tuple<std::common_reference_t<TQual<Refs>, UQual<UTypes>>...>;
};

template <typename... UTypes,
          typename... Refs,
          template <typename>
          class TQual,
          template <typename>
          class UQual>
struct basic_common_reference<std::tuple<UTypes...>,
                              gst::detail::zip_reference<Refs...>,
                              TQual,
                              UQual>
{
  using type = std::tuple<std::common_reference_t<TQual<UTypes>, UQual<Refs>>...>;
};

template <typename... Refs1,
          typename... Refs2,
          template <typename>
          class TQual,
          template <typename>
          class UQual>
struct basic_common_reference<gst::detail::zip_reference<Refs1...>,
                              gst::detail::zip_reference<Refs2...>,
                              TQual,
                              UQual>
{
  using type = std::tuple<std::common_reference_t<TQual<Refs1>, UQual<Refs2>>...>;
};
#endif
} // namespace std

#endif // GST_ZIP_VIEW_HPP
