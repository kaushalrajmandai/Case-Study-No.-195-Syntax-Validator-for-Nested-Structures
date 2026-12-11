Compiler: 13.3.0  flags: -std=c++17 -O2

## Table 1 - median runtime (ms), valid inputs

| workload | size | counter | simple stack | parser |
|---|---|---|---|---|
| random nested | 1,000,000 | 4.550 | 6.273 | 6.681 |
| random nested | 10,000,000 | 45.936 | 62.959 | 67.548 |
| deep nesting | 1,000,000 | 0.719 | 1.641 | 2.518 |
| deep nesting | 10,000,000 | 7.325 | 79.890 | 117.102 |
| flat | 999,996 | 0.742 | 1.425 | 3.291 |
| flat | 9,999,996 | 7.551 | 13.963 | 32.213 |
| string-heavy | 1,000,004 | <0.001 (WRONG verdict) | <0.001 (WRONG verdict) | 5.832 |
| string-heavy | 10,000,003 | <0.001 (WRONG verdict) | <0.001 (WRONG verdict) | 58.598 |

## Table 2 - peak extra heap memory during one call

| workload | size | simple stack | parser | max depth |
|---|---|---|---|---|
| random nested | 1,000,000 | 1.5 KB | 2.2 KB | 50 |
| random nested | 10,000,000 | 1.5 KB | 2.2 KB | 50 |
| deep nesting | 1,000,000 | 12.0 MB | 18.0 MB | 500,000 |
| deep nesting | 10,000,000 | 192.0 MB | 288.0 MB | 5,000,000 |
| flat | 999,996 | 16 B | 24 B | 1 |
| flat | 9,999,996 | 16 B | 24 B | 1 |
| string-heavy | 1,000,004 | 0 B (stopped early) | 288 B | 8 |
| string-heavy | 10,000,003 | 0 B (stopped early) | 288 B | 8 |

## Table 3 - operation counts (parser), 1M chars

| workload | chars examined | pushes | pops | comparisons | max depth |
|---|---|---|---|---|---|
| random nested | 1,000,000 | 222,802 | 222,802 | 222,802 | 50 |
| deep nesting | 1,000,000 | 500,000 | 500,000 | 500,000 | 500,000 |
| flat | 999,996 | 499,998 | 499,998 | 499,998 | 1 |
| string-heavy | 1,000,004 | 161,699 | 161,699 | 161,699 | 8 |

## Table 4 - accuracy against the oracle

| corpus | inputs (valid) | approach | right valid/invalid verdict | exactly right (verdict + error type + index) |
|---|---|---|---|---|
| A: no quotes | 10,000 (880) | Counter | 9,995 (100.0%) | 5,924 (59.2%) |
| A: no quotes | 10,000 (880) | Simple stack | 10,000 (100.0%) | 10,000 (100.0%) |
| A: no quotes | 10,000 (880) | Context-aware parser | 10,000 (100.0%) | 10,000 (100.0%) |
| B: quotes/escapes | 10,000 (843) | Counter | 9,609 (96.1%) | 4,535 (45.4%) |
| B: quotes/escapes | 10,000 (843) | Simple stack | 9,620 (96.2%) | 6,632 (66.3%) |
| B: quotes/escapes | 10,000 (843) | Context-aware parser | 10,000 (100.0%) | 10,000 (100.0%) |
| C: mutated configs | 5,000 (2,084) | Counter | 2,915 (58.3%) | 120 (2.4%) |
| C: mutated configs | 5,000 (2,084) | Simple stack | 2,916 (58.3%) | 296 (5.9%) |
| C: mutated configs | 5,000 (2,084) | Context-aware parser | 5,000 (100.0%) | 5,000 (100.0%) |

## Table 5 - early exit, parser, ~10M chars

| stray ')' at | error index | chars examined | median ms |
|---|---|---|---|
| start | 0 | 1 | 0.000 |
| middle | 4,999,998 | 4,999,999 | 16.361 |
| end | 9,999,996 | 9,999,997 | 32.689 |
| none | -1 | 9,999,996 | 32.775 |

## Table 6 - stack representation, 1M chars

| workload | vector | deque | linked list |
|---|---|---|---|
| random nested | 5.38 ms, 1.5 KB | 5.60 ms, 1.1 KB | 8.58 ms, 1.6 KB |
| deep nesting | 3.94 ms, 12.0 MB | 1.78 ms, 7.9 MB | 7.21 ms, 15.3 MB |

## Table 7 - fitted scaling exponent (time ~ n^k, sizes 10^4 to 10^7)

| workload | parser k | simple stack k |
|---|---|---|
| random nested | 1.02 | 1.01 |
| deep nesting | 1.24 | 1.24 |
| flat | 1.00 | 1.00 |
| string-heavy | 1.03 | n/a (stops early) |
