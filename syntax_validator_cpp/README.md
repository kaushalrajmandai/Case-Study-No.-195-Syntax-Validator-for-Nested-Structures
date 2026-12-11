# Syntax Validator for Nested Structures (C++17)

DSA II, Case Study No. 195. Finds the first unbalanced bracket in a config text and
reports its type, index (0-based byte offset), line and column (1-based).

## Files
| file | what it is |
|---|---|
| validator.hpp / validator.cpp | the three approaches: counter, simple stack, context-aware parser |
| validator_cli.cpp | command line tool: `./validate FILE [--multiline-strings] [--max-depth N] [--baseline]` |
| oracle.hpp / oracle.cpp | independent checker (regex tokeniser + recursive descent) used as ground truth |
| generators.hpp | reproducible input generators (own RNG, same inputs on every machine) |
| stack_variants.hpp | same loop over std::vector, std::deque and std::list |
| test_validator.cpp | tests (hand cases, oracle comparison, stress) |
| benchmark.cpp | timing, memory, operation counts, accuracy; writes results/raw.jsonl |
| make_figures.py | turns raw.jsonl into results/tables.md and the PNG figures (plotting only) |

## Run
    make test        # builds and runs all tests, prints "N checks, 0 failed"
    make bench       # runs ./benchmark (about 10 s) then python3 make_figures.py
    make validate && ./validate sample.txt

Needs g++ or clang++ with C++17. `make bench` needs python3 with matplotlib and numpy for the graphs only.

## Rules (assumptions)
- Brackets: `()` `[]` `{}`. Strings: `"..."` and `'...'`, a backslash escapes the next character inside a string.
- Strings cannot span lines unless `--multiline-strings` is given. There is no comment syntax.
- Only `\n` starts a new line; `\r` is an ordinary character.
- Positions are bytes, so a multi-byte UTF-8 character counts as several columns.
- Known limitation: an apostrophe in a comment (`# don't`) is read as the start of a string.

## Complexity
Time O(n), extra space O(d) where d is the peak nesting depth; it stops at the first error.
