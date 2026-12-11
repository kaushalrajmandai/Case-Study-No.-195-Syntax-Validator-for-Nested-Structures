#include "oracle.hpp"

#include <regex>
#include <vector>

namespace sv {
namespace {

struct Tok { int kind; char ch; int64_t pos; };   // kind: 1 bad quote, 2 opener, 3 closer
struct Stop { Error e; int64_t idx; int64_t opener; };

char want_closer(char o) { return o == '(' ? ')' : o == '[' ? ']' : '}'; }  // own copy on purpose

// Parse a sequence of items. Returns when a closer or the end of tokens is reached.
void seq(const std::vector<Tok>& t, size_t& p, const Tok* opener) {
    while (p < t.size()) {
        const Tok& k = t[p];
        if (k.kind == 1) throw Stop{Error::UnterminatedString, k.pos, -1};
        if (k.kind == 2) {
            ++p;
            seq(t, p, &k);          // returns right after consuming the matching closer
            continue;
        }
        // closer
        if (!opener) throw Stop{Error::UnexpectedCloser, k.pos, -1};
        if (k.ch != want_closer(opener->ch)) throw Stop{Error::Mismatch, k.pos, opener->pos};
        ++p;
        return;
    }
    if (opener) throw Stop{Error::UnclosedOpener, opener->pos, -1};
}

}  // namespace

Verdict oracle_check(const std::string& text, bool multiline) {
    static const std::regex single(
        R"RX("(?:[^"\\\n]|\\[^\n])*"|'(?:[^'\\\n]|\\[^\n])*'|(["'])|([(\[{])|([)\]}]))RX");
    static const std::regex multi(
        R"RX("(?:[^"\\]|\\[\s\S])*"|'(?:[^'\\]|\\[\s\S])*'|(["'])|([(\[{])|([)\]}]))RX");
    const std::regex& re = multiline ? multi : single;

    std::vector<Tok> toks;
    for (std::sregex_iterator it(text.begin(), text.end(), re), end; it != end; ++it) {
        const std::smatch& m = *it;
        const int64_t pos = (int64_t)m.position(0);
        if (m[1].matched) toks.push_back({1, m[1].str()[0], pos});
        else if (m[2].matched) toks.push_back({2, m[2].str()[0], pos});
        else if (m[3].matched) toks.push_back({3, m[3].str()[0], pos});
        // otherwise a complete string: ignored
    }
    Verdict v;
    try {
        size_t p = 0;
        seq(toks, p, nullptr);
    } catch (const Stop& s) {
        v.ok = false;
        v.error = s.e;
        v.index = s.idx;
        v.opener_index = s.opener;
    }
    return v;
}

}  // namespace sv
