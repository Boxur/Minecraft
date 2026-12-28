#ifndef RESULT_HPP_
#define RESULT_HPP_

#include <concepts>
#include <cstdint>
#include <expected>
#include <initializer_list>
#include <string>
#include <type_traits>
#include <utility>

struct Error {
  std::string error_message;
  std::uint32_t error_code{};
};

template <class T> struct Result;

// Constraint for "construct/assign the value from U": excludes Result itself,
// in_place_t and the wrapped expected so the copy/move overloads win.
template <class U, class T>
concept ValueInitFor =
    !std::same_as<std::remove_cvref_t<U>, Result<T>> &&
    !std::same_as<std::remove_cvref_t<U>, std::in_place_t> &&
    !std::same_as<std::remove_cvref_t<U>, std::expected<T, Error>> &&
    !std::same_as<std::remove_cvref_t<U>, Error> &&
    std::is_constructible_v<T, U>;

template <class T> struct [[nodiscard("Check for error value")]] Result {
  using TypeLReference = std::add_lvalue_reference_t<T>;
  using TypeConstLReference = std::add_lvalue_reference_t<const T>;

  using TypeRReference = std::add_rvalue_reference_t<T>;
  using TypeConstRReference = std::add_rvalue_reference_t<const T>;

  std::expected<T, Error> exp;

  constexpr Result() = default;
  constexpr Result(const Result &) = default;
  constexpr Result(Result &&) = default;

  constexpr Result(const std::expected<T, Error> &e);
  constexpr Result(std::expected<T, Error> &&e);

  constexpr Result(const Error &err);
  constexpr Result(Error &&err);

  template <class U = T>
    requires ValueInitFor<U, T>
  constexpr explicit(!std::is_convertible_v<U, T>) Result(U &&v);

  template <class G>
    requires std::is_constructible_v<Error, const G &>
  constexpr explicit(!std::is_convertible_v<const G &, Error>)
      Result(const std::unexpected<G> &u);

  template <class G>
    requires std::is_constructible_v<Error, G>
  constexpr explicit(!std::is_convertible_v<G, Error>)
      Result(std::unexpected<G> &&u);

  template <class... Args>
    requires std::is_constructible_v<T, Args...>
  constexpr explicit Result(std::in_place_t, Args &&...args);

  template <class V, class... Args>
    requires std::is_constructible_v<T, std::initializer_list<V> &, Args...>
  constexpr explicit Result(std::in_place_t, std::initializer_list<V> il,
                            Args &&...args);

  template <class... Args>
    requires std::is_constructible_v<Error, Args...>
  constexpr explicit Result(std::unexpect_t, Args &&...args);

  template <class V, class... Args>
    requires std::is_constructible_v<Error, std::initializer_list<V> &, Args...>
  constexpr explicit Result(std::unexpect_t, std::initializer_list<V> il,
                            Args &&...args);

  constexpr ~Result() = default;

  constexpr Result &operator=(const Result &) = default;
  constexpr Result &operator=(Result &&) = default;

  constexpr Result &operator=(const std::expected<T, Error> &e);
  constexpr Result &operator=(std::expected<T, Error> &&e);

  template <class U = T>
    requires ValueInitFor<U, T> && std::is_assignable_v<TypeLReference, U>
  constexpr Result &operator=(U &&v);

  template <class G>
    requires std::is_constructible_v<Error, const G &> &&
             std::is_assignable_v<Error &, const G &>
  constexpr Result &operator=(const std::unexpected<G> &u);

  template <class G>
    requires std::is_constructible_v<Error, G> &&
             std::is_assignable_v<Error &, G>
  constexpr Result &operator=(std::unexpected<G> &&u);

  constexpr Result &operator=(const Error &err);
  constexpr Result &operator=(Error &&err);

  constexpr TypeLReference operator*() & noexcept;
  constexpr TypeConstLReference operator*() const & noexcept;
  constexpr TypeRReference operator*() && noexcept;
  constexpr TypeConstRReference operator*() const && noexcept;

  constexpr T *operator->() noexcept;
  constexpr const T *operator->() const noexcept;

  constexpr explicit operator bool() const noexcept;
  constexpr bool has_value() const noexcept;

  constexpr TypeLReference value() &;
  constexpr TypeConstLReference value() const &;
  constexpr TypeRReference value() &&;
  constexpr TypeConstRReference value() const &&;

  constexpr Error &error() & noexcept;
  constexpr const Error &error() const & noexcept;
  constexpr Error &&error() && noexcept;
  constexpr const Error &&error() const && noexcept;
};

template <class T>
constexpr Result<T>::Result(const std::expected<T, Error> &e) : exp(e) {}

template <class T>
constexpr Result<T>::Result(std::expected<T, Error> &&e) : exp(std::move(e)) {}

template <class T>
constexpr Result<T>::Result(const Error &err) : exp(std::unexpect, err) {}

template <class T>
constexpr Result<T>::Result(Error &&err) : exp(std::unexpect, std::move(err)) {}

template <class T>
template <class U>
  requires ValueInitFor<U, T>
constexpr Result<T>::Result(U &&v) : exp(std::forward<U>(v)) {}

template <class T>
template <class G>
  requires std::is_constructible_v<Error, const G &>
constexpr Result<T>::Result(const std::unexpected<G> &u) : exp(u) {}

template <class T>
template <class G>
  requires std::is_constructible_v<Error, G>
constexpr Result<T>::Result(std::unexpected<G> &&u) : exp(std::move(u)) {}

template <class T>
template <class... Args>
  requires std::is_constructible_v<T, Args...>
constexpr Result<T>::Result(std::in_place_t, Args &&...args)
    : exp(std::in_place, std::forward<Args>(args)...) {}

template <class T>
template <class V, class... Args>
  requires std::is_constructible_v<T, std::initializer_list<V> &, Args...>
constexpr Result<T>::Result(std::in_place_t, std::initializer_list<V> il,
                            Args &&...args)
    : exp(std::in_place, il, std::forward<Args>(args)...) {}

template <class T>
template <class... Args>
  requires std::is_constructible_v<Error, Args...>
constexpr Result<T>::Result(std::unexpect_t, Args &&...args)
    : exp(std::unexpect, std::forward<Args>(args)...) {}

template <class T>
template <class V, class... Args>
  requires std::is_constructible_v<Error, std::initializer_list<V> &, Args...>
constexpr Result<T>::Result(std::unexpect_t, std::initializer_list<V> il,
                            Args &&...args)
    : exp(std::unexpect, il, std::forward<Args>(args)...) {}

template <class T>
constexpr Result<T> &Result<T>::operator=(const std::expected<T, Error> &e) {
  exp = e;
  return *this;
}

template <class T>
constexpr Result<T> &Result<T>::operator=(std::expected<T, Error> &&e) {
  exp = std::move(e);
  return *this;
}

template <class T>
template <class U>
  requires ValueInitFor<U, T> &&
           std::is_assignable_v<std::add_lvalue_reference_t<T>, U>
constexpr Result<T> &Result<T>::operator=(U &&v) {
  exp = std::forward<U>(v);
  return *this;
}

template <class T>
template <class G>
  requires std::is_constructible_v<Error, const G &> &&
           std::is_assignable_v<Error &, const G &>
constexpr Result<T> &Result<T>::operator=(const std::unexpected<G> &u) {
  exp = u;
  return *this;
}

template <class T>
template <class G>
  requires std::is_constructible_v<Error, G> && std::is_assignable_v<Error &, G>
constexpr Result<T> &Result<T>::operator=(std::unexpected<G> &&u) {
  exp = std::move(u);
  return *this;
}

template <class T> constexpr Result<T> &Result<T>::operator=(const Error &err) {
  exp = std::unexpected<Error>(err);
  return *this;
}

template <class T> constexpr Result<T> &Result<T>::operator=(Error &&err) {
  exp = std::unexpected<Error>(std::move(err));
  return *this;
}

template <class T>
constexpr Result<T>::TypeLReference Result<T>::operator*() & noexcept {
  return *exp;
}

template <class T>
constexpr Result<T>::TypeConstLReference
Result<T>::operator*() const & noexcept {
  return *exp;
}

template <class T>
constexpr Result<T>::TypeRReference Result<T>::operator*() && noexcept {
  return *std::move(exp);
}

template <class T>
constexpr Result<T>::TypeConstRReference
Result<T>::operator*() const && noexcept {
  return *std::move(exp);
}

template <class T> constexpr T *Result<T>::operator->() noexcept {
  return exp.operator->();
}

template <class T> constexpr const T *Result<T>::operator->() const noexcept {
  return exp.operator->();
}

template <class T> constexpr Result<T>::operator bool() const noexcept {
  return static_cast<bool>(exp);
}

template <class T> constexpr bool Result<T>::has_value() const noexcept {
  return exp.has_value();
}

template <class T> constexpr Result<T>::TypeLReference Result<T>::value() & {
  return exp.value();
}

template <class T>
constexpr Result<T>::TypeConstLReference Result<T>::value() const & {
  return exp.value();
}

template <class T> constexpr Result<T>::TypeRReference Result<T>::value() && {
  return std::move(exp).value();
}

template <class T>
constexpr Result<T>::TypeConstRReference Result<T>::value() const && {
  return std::move(exp).value();
}

template <class T> constexpr Error &Result<T>::error() & noexcept {
  return exp.error();
}

template <class T> constexpr const Error &Result<T>::error() const & noexcept {
  return exp.error();
}

template <class T> constexpr Error &&Result<T>::error() && noexcept {
  return std::move(exp).error();
}

template <class T>
constexpr const Error &&Result<T>::error() const && noexcept {
  return std::move(exp).error();
}

#endif
