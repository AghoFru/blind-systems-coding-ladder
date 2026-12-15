#include "errors.hpp"

void raise(ErrKind kind, const std::string& msg) { throw SqlError(kind, msg); }
