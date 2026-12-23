#pragma once
#include <utility>
#include <variant>
namespace ddr {
// Minimal expected-like type (C++20; std::expected is C++23).
template <class T, class E>
class Result {
 public:
  static Result ok(T value) { return Result(std::in_place_index<0>, std::move(value)); }
  static Result err(E error) { return Result(std::in_place_index<1>, std::move(error)); }
  [[nodiscard]] bool hasValue() const noexcept { return storage_.index() == 0; }
  explicit operator bool() const noexcept { return hasValue(); }
  [[nodiscard]] const T* value() const noexcept { return std::get_if<0>(&storage_); }
  [[nodiscard]] T* value() noexcept { return std::get_if<0>(&storage_); }
  [[nodiscard]] const E* error() const noexcept { return std::get_if<1>(&storage_); }
 private:
  template <std::size_t I, class U>
  Result(std::in_place_index_t<I> tag, U&& v) : storage_(tag, std::forward<U>(v)) {}
  std::variant<T, E> storage_;
};
}  // namespace ddr
