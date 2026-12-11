// Syntax validator for nested structures - DSA II, Case Study No. 195 (stacks, parsing)
//
// Three approaches, so they can be compared:
//   counter_validate       baseline 0: one counter per bracket type, order ignored
//   simple_stack_validate  baseline 1: plain stack, every character is a token
//   parse_validate         preferred : stack + string/escape awareness + line/col
//
// Each returns a Result describing the FIRST problem found scanning left to right.
// Brackets: ( ) [ ] { }.  Quotes: "..." and '...' (a backslash escapes the next char).
// index is a 0-based BYTE offset; line and col are 1-based (col counts bytes).
#pragma once
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>

namespace sv {

enum class Error {
    None,
    UnexpectedCloser,    // a closer with nothing open
    Mismatch,            // a closer of the wrong type
    UnclosedOpener,      // an opener still open at end of input
    UnterminatedString,  // a quote that is never closed
    DepthExceeded        // safeguard, only when Options::max_depth is set
};

const char* to_string(Error e);

struct Result {
    bool ok = true;
    Error error = Error::None;
    int64_t index = -1;          // position of the reported character (-1 = not available)
    int64_t line = -1, col = -1;
    char found = 0;              // the offending character
    char expected = 0;           // the closer that was expected
    int64_t opener_index = -1;   // Mismatch only: where the opener was
    int64_t opener_line = -1, opener_col = -1;
    size_t unclosed = 0;         // UnclosedOpener only: how many are still open
    std::string message() const;
};

struct Options {
    bool multiline_strings = false;  // allow a quoted string to run across lines
    size_t max_depth = 0;            // 0 = no limit
};

// Optional operation counters; pass nullptr for timing runs.
struct Stats {
    size_t chars = 0;        // characters examined
    size_t pushes = 0;
    size_t pops = 0;
    size_t comparisons = 0;  // opener/closer type comparisons
    size_t max_depth = 0;    // peak stack size
};

Result counter_validate(std::string_view text, Stats* stats = nullptr);
Result simple_stack_validate(std::string_view text, Stats* stats = nullptr);
Result parse_validate(std::string_view text, const Options& opt = Options{}, Stats* stats = nullptr);

constexpr char closer_of(char open) { return open == '(' ? ')' : open == '[' ? ']' : '}'; }
constexpr char opener_of(char close) { return close == ')' ? '(' : close == ']' ? '[' : '{'; }

// Size of one stack frame, for the report.
size_t simple_frame_bytes();
size_t parser_frame_bytes();

}  // namespace sv
