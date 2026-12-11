// The same bracket-matching loop over three stack representations.
#pragma once
#include <cstdint>
#include <deque>
#include <list>
#include <string_view>
#include <utility>
#include <vector>

namespace sv {

struct VFrame { size_t idx; char ch; };

// returns {valid, index of the problem (-1 if valid)}; brackets only, quotes ignored
template <class Stack>
std::pair<bool, int64_t> check_with(std::string_view t) {
    Stack st;
    for (size_t i = 0; i < t.size(); ++i) {
        const char c = t[i];
        if (c == '(' || c == '[' || c == '{') st.push_back(VFrame{i, c});
        else if (c == ')' || c == ']' || c == '}') {
            if (st.empty()) return {false, (int64_t)i};
            const char o = st.back().ch;
            st.pop_back();
            const char want = o == '(' ? ')' : o == '[' ? ']' : '}';
            if (want != c) return {false, (int64_t)i};
        }
    }
    if (!st.empty()) return {false, (int64_t)st.back().idx};
    return {true, -1};
}

inline std::pair<bool, int64_t> check_vector(std::string_view t) { return check_with<std::vector<VFrame>>(t); }
inline std::pair<bool, int64_t> check_deque(std::string_view t) { return check_with<std::deque<VFrame>>(t); }
inline std::pair<bool, int64_t> check_list(std::string_view t) { return check_with<std::list<VFrame>>(t); }

}  // namespace sv
