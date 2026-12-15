#pragma once
#include <exception>
#include <string>
#include <utility>

// The kind is not printed, but callers can tell user mistakes from internal failures.
enum class ErrKind { Syntax, Catalog, Type, Runtime };

// The only error type the engine throws.
class SqlError : public std::exception {
 public:
  SqlError(ErrKind k, std::string m) : kind(k), msg(std::move(m)) {}
  const char* what() const noexcept override { return msg.c_str(); }
  ErrKind kind;
  std::string msg;  // kept as a string because messages may hold NUL bytes
};

[[noreturn]] void raise(ErrKind kind, const std::string& msg);
