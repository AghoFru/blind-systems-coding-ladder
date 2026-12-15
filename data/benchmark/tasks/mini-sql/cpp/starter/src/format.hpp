#pragma once
#include <string>

#include "exec.hpp"

// Renders a result the way the REPL prints it, without a trailing newline.
std::string formatResult(const Result& res);
