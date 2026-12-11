// Usage: ./validate FILE [--multiline-strings] [--max-depth N] [--baseline]
// Prints the first error (or OK). Exit code 0 = valid, 1 = invalid, 2 = usage / read error.
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iostream>
#include <sstream>

#include "validator.hpp"

int main(int argc, char** argv) {
    if (argc < 2) {
        std::cerr << "usage: validate FILE [--multiline-strings] [--max-depth N] [--baseline]\n";
        return 2;
    }
    sv::Options opt;
    bool baseline = false;
    for (int a = 2; a < argc; ++a) {
        if (!std::strcmp(argv[a], "--multiline-strings")) opt.multiline_strings = true;
        else if (!std::strcmp(argv[a], "--baseline")) baseline = true;
        else if (!std::strcmp(argv[a], "--max-depth") && a + 1 < argc) opt.max_depth = std::strtoull(argv[++a], nullptr, 10);
        else { std::cerr << "unknown option: " << argv[a] << "\n"; return 2; }
    }
    std::ifstream in(argv[1], std::ios::binary);
    if (!in) { std::cerr << "cannot open " << argv[1] << "\n"; return 2; }
    std::stringstream buf;
    buf << in.rdbuf();
    const std::string text = buf.str();
    const sv::Result r = baseline ? sv::simple_stack_validate(text) : sv::parse_validate(text, opt);
    std::cout << r.message() << "\n";
    return r.ok ? 0 : 1;
}
