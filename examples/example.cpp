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
}
