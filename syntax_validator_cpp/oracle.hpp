// Independent oracle: a regex tokeniser + recursive-descent parser.
// It shares no scanning code with validator.cpp, so agreement between the two is
// real evidence. Small inputs only (std::regex and recursion are slow / deep).
#pragma once
#include <cstdint>
#include <string>
#include "validator.hpp"

namespace sv {
struct Verdict {
    bool ok = true;
    Error error = Error::None;
    int64_t index = -1;         // reported position
    int64_t opener_index = -1;  // Mismatch only
};
Verdict oracle_check(const std::string& text, bool multiline_strings);
}  // namespace sv
