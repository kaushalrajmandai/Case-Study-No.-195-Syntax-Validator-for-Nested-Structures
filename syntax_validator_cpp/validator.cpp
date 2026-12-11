#include "validator.hpp"

#include <algorithm>
#include <vector>

namespace sv {

const char* to_string(Error e) {
    switch (e) {
        case Error::None: return "OK";
        case Error::UnexpectedCloser: return "UNEXPECTED_CLOSER";
        case Error::Mismatch: return "MISMATCH";
        case Error::UnclosedOpener: return "UNCLOSED_OPENER";
        case Error::UnterminatedString: return "UNTERMINATED_STRING";
        case Error::DepthExceeded: return "DEPTH_EXCEEDED";
    }
    return "?";
}

std::string Result::message() const {
    if (ok) return "OK: all delimiters are balanced";
    auto q = [](char c) { return std::string("'") + c + "'"; };
    std::string where;
    if (index < 0) where = "end of input";
    else if (line >= 0)
        where = "line " + std::to_string(line) + ", col " + std::to_string(col) +
                " (index " + std::to_string(index) + ")";
    else where = "index " + std::to_string(index);
    switch (error) {
        case Error::UnexpectedCloser:
            return "Unexpected " + q(found) + " at " + where + ": nothing is open";
        case Error::Mismatch: {
            std::string opened = opener_line >= 0
                ? "line " + std::to_string(opener_line) + ", col " + std::to_string(opener_col)
                : "index " + std::to_string(opener_index);
            return "Mismatch at " + where + ": found " + q(found) + " but expected " + q(expected) +
                   " to close the " + q(opener_of(expected)) + " opened at " + opened;
        }
        case Error::UnclosedOpener:
            if (found == 0) return "Unclosed brackets at end of input (" + std::to_string(unclosed) + " in total)";
            return "Unclosed " + q(found) + " at " + where + ": expected " + q(expected) +
                   " before end of input (" + std::to_string(unclosed) + " unclosed in total)";
        case Error::UnterminatedString:
            return "String starting with " + q(found) + " at " + where + " is never terminated";
        case Error::DepthExceeded:
            return "Nesting is deeper than the allowed maximum at " + where;
        case Error::None: break;
    }
    return "error";
}

namespace {

Result fail(Error e, int64_t idx, int64_t line, int64_t col, char found) {
    Result r;
    r.ok = false;
    r.error = e;
    r.index = idx;
    r.line = line;
    r.col = col;
    r.found = found;
    return r;
}

struct SimpleFrame { size_t idx; char ch; };                       // 16 bytes
struct ParserFrame { size_t idx; uint32_t line; uint32_t col; char ch; };  // 24 bytes

// text[i] is a quote. On success moves i past the closing quote (and updates
// line / line_start for newlines inside) and returns true; returns false if the
// string is never closed.
bool skip_string(std::string_view t, size_t& i, bool multiline, int64_t& line, size_t& line_start) {
    const size_t n = t.size();
    const char quote = t[i];
    size_t j = i + 1;
    int64_t ln = line;
    size_t ls = line_start;
    while (j < n) {
        const char c = t[j];
        if (c == quote) {
            i = j + 1;
            line = ln;
            line_start = ls;
            return true;
        }
        if (c == '\\') {
            if (j + 1 >= n) return false;            // backslash at the very end
            if (t[j + 1] == '\n') {
                if (!multiline) return false;
                ++ln;
                ls = j + 2;
            }
            j += 2;                                  // skip the escaped character
            continue;
        }
        if (c == '\n') {
            if (!multiline) return false;
            ++ln;
            ls = j + 1;
        }
        ++j;
    }
    return false;
}

}  // namespace

size_t simple_frame_bytes() { return sizeof(SimpleFrame); }
size_t parser_frame_bytes() { return sizeof(ParserFrame); }

// ------------------------------------------------------------------------
// Baseline 0: counters only. Cannot see ordering, so "([)]" passes.
// ------------------------------------------------------------------------
Result counter_validate(std::string_view text, Stats* stats) {
    int64_t count[3] = {0, 0, 0};
    const size_t n = text.size();
    for (size_t i = 0; i < n; ++i) {
        switch (text[i]) {
            case '(': ++count[0]; break;
            case '[': ++count[1]; break;
            case '{': ++count[2]; break;
            case ')': if (--count[0] < 0) { if (stats) stats->chars = i + 1; return fail(Error::UnexpectedCloser, (int64_t)i, -1, -1, ')'); } break;
            case ']': if (--count[1] < 0) { if (stats) stats->chars = i + 1; return fail(Error::UnexpectedCloser, (int64_t)i, -1, -1, ']'); } break;
            case '}': if (--count[2] < 0) { if (stats) stats->chars = i + 1; return fail(Error::UnexpectedCloser, (int64_t)i, -1, -1, '}'); } break;
            default: break;
        }
    }
    if (stats) stats->chars = n;
    const int64_t left = count[0] + count[1] + count[2];
    if (left) {
        Result r = fail(Error::UnclosedOpener, -1, -1, -1, 0);   // position unknown
        r.unclosed = (size_t)left;
        return r;
    }
    return Result{};
}

// ------------------------------------------------------------------------
// Baseline 1: simple stack. Every character is a token; quotes mean nothing.
// ------------------------------------------------------------------------
Result simple_stack_validate(std::string_view text, Stats* stats) {
    std::vector<SimpleFrame> stack;
    const size_t n = text.size();
    Result res;
    bool failed = false;
    size_t last = 0;
    for (size_t i = 0; i < n; ++i) {
        last = i + 1;
        const char ch = text[i];
        if (ch == '(' || ch == '[' || ch == '{') {
            stack.push_back(SimpleFrame{i, ch});
            if (stats) {
                ++stats->pushes;
                if (stack.size() > stats->max_depth) stats->max_depth = stack.size();
            }
        } else if (ch == ')' || ch == ']' || ch == '}') {
            if (stack.empty()) {
                res = fail(Error::UnexpectedCloser, (int64_t)i, -1, -1, ch);
                failed = true;
                break;
            }
            const SimpleFrame top = stack.back();
            stack.pop_back();
            if (stats) { ++stats->pops; ++stats->comparisons; }
            if (closer_of(top.ch) != ch) {
                res = fail(Error::Mismatch, (int64_t)i, -1, -1, ch);
                res.expected = closer_of(top.ch);
                res.opener_index = (int64_t)top.idx;
                failed = true;
                break;
            }
        }
    }
    if (stats) stats->chars = last;
    if (!failed && !stack.empty()) {
        const SimpleFrame top = stack.back();
        res = fail(Error::UnclosedOpener, (int64_t)top.idx, -1, -1, top.ch);
        res.expected = closer_of(top.ch);
        res.unclosed = stack.size();
        failed = true;
    }
    return failed ? res : Result{};
}

// ------------------------------------------------------------------------
// Preferred approach: context-aware parser.
// ------------------------------------------------------------------------
Result parse_validate(std::string_view text, const Options& opt, Stats* stats) {
    const size_t n = text.size();
    std::vector<ParserFrame> stack;
    size_t i = 0;
    int64_t line = 1;
    size_t line_start = 0;
    Result res;
    bool failed = false;

    while (i < n && !failed) {
        const char ch = text[i];
        switch (ch) {
            case '(': case '[': case '{':
                if (opt.max_depth && stack.size() >= opt.max_depth) {
                    res = fail(Error::DepthExceeded, (int64_t)i, line, (int64_t)(i - line_start + 1), ch);
                    failed = true;
                    break;
                }
                stack.push_back(ParserFrame{i, (uint32_t)line, (uint32_t)(i - line_start + 1), ch});
                if (stats) {
                    ++stats->pushes;
                    if (stack.size() > stats->max_depth) stats->max_depth = stack.size();
                }
                ++i;
                break;
            case ')': case ']': case '}': {
                const int64_t col = (int64_t)(i - line_start + 1);
                if (stack.empty()) {
                    res = fail(Error::UnexpectedCloser, (int64_t)i, line, col, ch);
                    failed = true;
                    break;
                }
                const ParserFrame top = stack.back();
                stack.pop_back();
                if (stats) { ++stats->pops; ++stats->comparisons; }
                if (closer_of(top.ch) != ch) {
                    res = fail(Error::Mismatch, (int64_t)i, line, col, ch);
                    res.expected = closer_of(top.ch);
                    res.opener_index = (int64_t)top.idx;
                    res.opener_line = top.line;
                    res.opener_col = top.col;
                    failed = true;
                    break;
                }
                ++i;
                break;
            }
            case '\n':
                ++line;
                ++i;
                line_start = i;
                break;
            case '"': case '\'': {
                size_t j = i;
                int64_t ln = line;
                size_t ls = line_start;
                if (!skip_string(text, j, opt.multiline_strings, ln, ls)) {
                    // reported at the opening quote (stats.chars is approximate here)
                    res = fail(Error::UnterminatedString, (int64_t)i, line, (int64_t)(i - line_start + 1), ch);
                    failed = true;
                    break;
                }
                i = j;
                line = ln;
                line_start = ls;
                break;
            }
            default:
                ++i;
        }
    }

    if (!failed && !stack.empty()) {
        const ParserFrame top = stack.back();
        res = fail(Error::UnclosedOpener, (int64_t)top.idx, top.line, top.col, top.ch);
        res.expected = closer_of(top.ch);
        res.unclosed = stack.size();
        failed = true;
    }
    if (stats) stats->chars = std::min(i + (failed ? 1 : 0), n);
    return failed ? res : Result{};
}

}  // namespace sv
