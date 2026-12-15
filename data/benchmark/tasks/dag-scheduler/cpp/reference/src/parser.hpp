#pragma once

#include <string>

#include "model.hpp"

// parse reads the job file text into a Problem and throws InputError on bad input.
Problem parse(const std::string& text);
