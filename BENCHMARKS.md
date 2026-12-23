<p align="center">
    <a href="./BENCHMARKS.md"><img alt="English" src="https://img.shields.io/badge/Language-English-1f6feb"></a>
    <a href="./BENCHMARKS.zh.md"><img alt="Simplified Chinese" src="https://img.shields.io/badge/Language-%E7%AE%80%E4%BD%93%E4%B8%AD%E6%96%87-0f766e"></a>
</p>

# Benchmarks

libjsonc prioritizes an easy-to-use API and JSONC extension support rather than
maximum throughput. It is not intended to compete on throughput with libraries
such as simdjson that are designed for that purpose. For a more comparable
baseline, we use nlohmann/json, a widely used library known for its convenient
API. simdjson was not measured here, so no quantitative comparison is implied.

Measured on 2026-12-23 using the 2.3.0 development working tree (commit
`37554a0` plus uncommitted changes), Windows 11 Pro
for Workstations x64 (build 26300), Intel Core i7-14700HX, MSVC 19.52.37032,
Ninja, and Release (`/O2 /Ob2 /DNDEBUG`). Exceptions are enabled,
`JSONC_USE_EXPECTED` is disabled, and the reference is nlohmann/json 3.11.3.

Benchmarks ran serially in three separate processes. Each timing is the median
of those results; each result is itself the median of seven samples after one
warm-up. This is one machine, not a universal ranking; short timings are
particularly sensitive to noise.

**Percentage definitions:** the baseline is 100%. Consumption = measured /
baseline × 100% (lower is better). Performance = baseline / measured × 100%
(higher is better): for time this is relative throughput for the same work;
for memory it is **memory efficiency**, not execution speed. Percentages use
the displayed values and are rounded to one decimal place. For example, 150%
consumption means 50% more time or memory than the baseline, not 150% more.

## Overview

512 entries with 8-byte keys; parse time and retained parse allocations.

| Type    |                 Metric | nlohmann baseline | libjsonc | Consumption | Performance / efficiency |
| ------- | ---------------------: | ----------------: | -------: | ----------: | -----------------------: |
| ordered |             Parse (µs) |           417.462 |   85.087 |       20.4% |                   490.6% |
| ordered | Parse retained (bytes) |             34199 |    84718 |      247.7% |                    40.4% |
| sorted  |             Parse (µs) |            89.962 |   69.025 |       76.7% |                   130.3% |
| sorted  | Parse retained (bytes) |             41056 |    57456 |      139.9% |                    71.5% |

## Pure JSON comparison

All types below are comment-free. `ordered` preserves insertion order and
`sorted` sorts by key. Ordered results use nlohmann ordered as their baseline;
sorted results use nlohmann sorted. Inputs have fixed-length
ASCII keys with a common prefix and signed integer values.

Construction inserts keys one at a time or uses a fixed-size `Json::object`
initializer list; bulk timing includes temporary construction and destruction.
Construction, parse, serialize and copy are per object and include result
destruction. Lookup, update and iteration measure one full sweep. Single insert
and erase are averaged over 64 separately prepared copies; preparation and
destruction are outside the timed interval. The inserted key follows the middle
key for sorted objects and appends for ordered objects; erase removes the
middle key. The benchmarks validate content, ordering, numeric types and
operations before measurement.

Memory is retained and peak requested bytes above the pre-operation baseline,
with the result alive. Input keys, input text and stack objects are excluded.
Only replaceable global C++ `new` allocations are counted, not RSS, `malloc`,
allocator metadata or other modules that bypass the replacement. Serialization
memory refers to the returned string. Memory results were identical in all runs.


### Choosing ordered or sorted

If neither insertion order nor key order is required and the workload is
unknown, **start with the default `json` (`ordered_json`)**. It is a useful
starting point for read-heavy workloads: ordered lookup and iteration were
substantially faster for 512 and 2048 entries with 8-byte keys in this test.
**Consider `sorted_json`** when memory or frequent individual insertions and
erasures matter more; it used less retained memory after parsing and was faster
for those mutations in all six flat-object cases. For long keys or small
objects the lookup trade-off changes, so measure the actual workload. These
results cover pure JSON, not the cost of storing JSONC comments.

The table compares the two libjsonc implementations directly, with `ordered`
as 100%. Timing rows show sorted throughput relative to ordered: above 100%
means sorted is faster. The final row is sorted/ordered retained memory
consumption: below 100% means sorted uses less. Columns are entry count / key
bytes. These are ratios of the displayed measurements in the tables below;
single-operation timings are particularly noisy. Insertion appends in ordered
objects but inserts at the sorted position in sorted objects, and the copies
used for insertions are not pre-reserved. See the capacity section for reserved
insertion measurements.

| Metric                     | 16 / 8 | 512 / 8 | 2048 / 8 | 16 / 128 | 512 / 128 | 2048 / 128 |
| -------------------------- | -----: | ------: | -------: | -------: | --------: | ---------: |
| Incremental construction   | 115.1% |   90.9% |    32.1% |   178.4% |     88.5% |      78.4% |
| Bulk construction          |  76.9% |   89.0% |    28.0% |   149.2% |     92.6% |      76.6% |
| Parse                      |  89.0% |  123.3% |    61.3% |   150.6% |    124.9% |      98.4% |
| Serialize                  | 115.3% |   92.5% |    91.3% |   107.9% |     97.6% |     100.3% |
| Copy                       |  39.7% |   54.8% |    36.1% |    72.4% |     64.3% |      59.2% |
| Insert                     | 711.9% | 7500.0% | 11157.7% |   188.6% |   4246.1% |    7072.5% |
| Erase                      | 132.5% |  960.5% |  1509.0% |   215.5% |    511.4% |     702.3% |
| Lookup hit sweep           |  43.9% |   17.6% |    12.8% |   366.2% |    106.1% |      85.0% |
| Lookup miss sweep          |  38.3% |   10.5% |     9.2% |   547.2% |    115.9% |     104.2% |
| Update sweep               |  48.1% |   29.0% |    24.3% |   283.0% |    131.9% |     110.2% |
| Iteration sweep            |  71.4% |   21.6% |    23.0% |    71.4% |     29.1% |      26.3% |
| Parse retained consumption |  81.5% |   67.8% |    77.6% |    90.7% |     82.8% |      88.8% |

### Ordered objects

#### 8-byte keys, 16 entries

| Metric                                    | nlohmann baseline | libjsonc ordered | Consumption | Performance / efficiency |
| ----------------------------------------- | ----------------: | ---------------: | ----------: | -----------------------: |
| Incremental construction (µs)             |             1.583 |            1.342 |       84.8% |                   118.0% |
| Bulk construction (µs)                    |             3.616 |            0.866 |       23.9% |                   417.6% |
| Parse (µs)                                |             2.673 |            1.680 |       62.9% |                   159.1% |
| Serialize (µs)                            |             0.910 |            0.664 |       73.0% |                   137.0% |
| Copy (µs)                                 |             0.325 |            0.276 |       84.9% |                   117.8% |
| Insert (ns/op)                            |               293 |              420 |      143.3% |                    69.8% |
| Erase (ns/op)                             |                70 |               53 |       75.7% |                   132.1% |
| Lookup hit sweep (µs)                     |             0.425 |            0.137 |       32.2% |                   310.2% |
| Lookup miss sweep (µs)                    |             0.682 |            0.097 |       14.2% |                   703.1% |
| Update sweep (µs)                         |             0.650 |            0.190 |       29.2% |                   342.1% |
| Iteration sweep (ns)                      |                51 |               25 |       49.0% |                   204.0% |
| Incremental construction retained (bytes) |               944 |             2336 |      247.5% |                    40.4% |
| Incremental construction peak (bytes)     |              1568 |             3584 |      228.6% |                    43.8% |
| Bulk construction retained (bytes)        |               944 |             2336 |      247.5% |                    40.4% |
| Bulk construction peak (bytes)            |              1832 |             3584 |      195.6% |                    51.1% |
| Parse retained (bytes)                    |               944 |             2336 |      247.5% |                    40.4% |
| Parse peak (bytes)                        |              1593 |             3584 |      225.0% |                    44.4% |
| Serialize retained (bytes)                |               236 |              236 |      100.0% |                   100.0% |
| Serialize peak (bytes)                    |               954 |              394 |       41.3% |                   242.1% |

#### 8-byte keys, 512 entries

| Metric                                    | nlohmann baseline | libjsonc ordered | Consumption | Performance / efficiency |
| ----------------------------------------- | ----------------: | ---------------: | ----------: | -----------------------: |
| Incremental construction (µs)             |           294.200 |           57.662 |       19.6% |                   510.2% |
| Bulk construction (µs)                    |           437.900 |           60.500 |       13.8% |                   723.8% |
| Parse (µs)                                |           417.462 |           85.087 |       20.4% |                   490.6% |
| Serialize (µs)                            |            18.150 |           13.512 |       74.4% |                   134.3% |
| Copy (µs)                                 |             4.925 |            9.562 |      194.2% |                    51.5% |
| Insert (ns/op)                            |              6039 |            13425 |      222.3% |                    45.0% |
| Erase (ns/op)                             |              1434 |             2065 |      144.0% |                    69.4% |
| Lookup hit sweep (µs)                     |           274.187 |            5.462 |        2.0% |                  5019.9% |
| Lookup miss sweep (µs)                    |           550.775 |            3.750 |        0.7% |                 14687.3% |
| Update sweep (µs)                         |           277.400 |            7.987 |        2.9% |                  3473.1% |
| Iteration sweep (ns)                      |              1137 |              434 |       38.2% |                   262.0% |
| Incremental construction retained (bytes) |             34199 |            84718 |      247.7% |                    40.4% |
| Incremental construction peak (bytes)     |             56990 |           130261 |      228.6% |                    43.8% |
| Bulk construction retained (bytes)        |             34199 |            84718 |      247.7% |                    40.4% |
| Bulk construction peak (bytes)            |             60334 |           130261 |      215.9% |                    46.3% |
| Parse retained (bytes)                    |             34199 |            84718 |      247.7% |                    40.4% |
| Parse peak (bytes)                        |             57015 |           130261 |      228.5% |                    43.8% |
| Serialize retained (bytes)                |              9059 |             9059 |      100.0% |                   100.0% |
| Serialize peak (bytes)                    |             15672 |            15112 |       96.4% |                   103.7% |

#### 8-byte keys, 2048 entries

| Metric                                    | nlohmann baseline | libjsonc ordered | Consumption | Performance / efficiency |
| ----------------------------------------- | ----------------: | ---------------: | ----------: | -----------------------: |
| Incremental construction (µs)             |          4414.250 |           83.500 |        1.9% |                  5286.5% |
| Bulk construction (µs)                    |          5786.350 |           87.250 |        1.5% |                  6631.9% |
| Parse (µs)                                |          5391.050 |          181.400 |        3.4% |                  2971.9% |
| Serialize (µs)                            |            70.400 |           49.000 |       69.6% |                   143.7% |
| Copy (µs)                                 |            23.750 |           25.300 |      106.5% |                    93.9% |
| Insert (ns/op)                            |             18693 |            40056 |      214.3% |                    46.7% |
| Erase (ns/op)                             |              5614 |             9054 |      161.3% |                    62.0% |
| Lookup hit sweep (µs)                     |          4396.350 |           21.000 |        0.5% |                 20935.0% |
| Lookup miss sweep (µs)                    |          8599.850 |           16.700 |        0.2% |                 51496.1% |
| Update sweep (µs)                         |          4389.250 |           31.950 |        0.7% |                 13737.9% |
| Iteration sweep (ns)                      |              4528 |             1970 |       43.5% |                   229.8% |
| Incremental construction retained (bytes) |            115175 |           295822 |      256.8% |                    38.9% |
| Incremental construction peak (bytes)     |            191966 |           449365 |      234.1% |                    42.7% |
| Bulk construction retained (bytes)        |            115175 |           295822 |      256.8% |                    38.9% |
| Bulk construction peak (bytes)            |            231478 |           449365 |      194.1% |                    51.5% |
| Parse retained (bytes)                    |            115175 |           295822 |      256.8% |                    38.9% |
| Parse peak (bytes)                        |            191991 |           449365 |      234.1% |                    42.7% |
| Serialize retained (bytes)                |             45697 |            45697 |      100.0% |                   100.0% |
| Serialize peak (bytes)                    |             76735 |            76175 |       99.3% |                   100.7% |

#### 128-byte keys, 16 entries

| Metric                                    | nlohmann baseline | libjsonc ordered | Consumption | Performance / efficiency |
| ----------------------------------------- | ----------------: | ---------------: | ----------: | -----------------------: |
| Incremental construction (µs)             |             3.546 |            2.839 |       80.1% |                   124.9% |
| Bulk construction (µs)                    |             5.753 |            3.203 |       55.7% |                   179.6% |
| Parse (µs)                                |             8.317 |            3.627 |       43.6% |                   229.3% |
| Serialize (µs)                            |             3.896 |            2.408 |       61.8% |                   161.8% |
| Copy (µs)                                 |             0.804 |            0.748 |       93.0% |                   107.5% |
| Insert (ns/op)                            |               714 |              264 |       37.0% |                   270.5% |
| Erase (ns/op)                             |               268 |              153 |       57.1% |                   175.2% |
| Lookup hit sweep (µs)                     |             0.654 |            1.505 |      230.1% |                    43.5% |
| Lookup miss sweep (µs)                    |             0.602 |            1.275 |      211.8% |                    47.2% |
| Update sweep (µs)                         |             1.455 |            1.517 |      104.3% |                    95.9% |
| Iteration sweep (ns)                      |                51 |               25 |       49.0% |                   204.0% |
| Incremental construction retained (bytes) |              3248 |             4640 |      142.9% |                    70.0% |
| Incremental construction peak (bytes)     |              5600 |             5600 |      100.0% |                   100.0% |
| Bulk construction retained (bytes)        |              3248 |             4640 |      142.9% |                    70.0% |
| Bulk construction peak (bytes)            |              6152 |             7904 |      128.5% |                    77.8% |
| Parse retained (bytes)                    |              3248 |             4640 |      142.9% |                    70.0% |
| Parse peak (bytes)                        |              5767 |             5600 |       97.1% |                   103.0% |
| Serialize retained (bytes)                |              3080 |             3080 |      100.0% |                   100.0% |
| Serialize peak (bytes)                    |              5694 |             5134 |       90.2% |                   110.9% |

#### 128-byte keys, 512 entries

| Metric                                    | nlohmann baseline | libjsonc ordered | Consumption | Performance / efficiency |
| ----------------------------------------- | ----------------: | ---------------: | ----------: | -----------------------: |
| Incremental construction (µs)             |           649.900 |           85.200 |       13.1% |                   762.8% |
| Bulk construction (µs)                    |           790.100 |          103.287 |       13.1% |                   765.0% |
| Parse (µs)                                |           758.850 |          120.900 |       15.9% |                   627.7% |
| Serialize (µs)                            |           122.850 |           66.587 |       54.2% |                   184.5% |
| Copy (µs)                                 |            20.725 |           20.250 |       97.7% |                   102.3% |
| Insert (ns/op)                            |             26462 |            13715 |       51.8% |                   192.9% |
| Erase (ns/op)                             |              9153 |             2429 |       26.5% |                   376.8% |
| Lookup hit sweep (µs)                     |           557.325 |           48.962 |        8.8% |                  1138.3% |
| Lookup miss sweep (µs)                    |           502.475 |           43.837 |        8.7% |                  1146.2% |
| Update sweep (µs)                         |           584.362 |           51.212 |        8.8% |                  1141.1% |
| Iteration sweep (ns)                      |              1139 |              593 |       52.1% |                   192.1% |
| Incremental construction retained (bytes) |            107927 |           158446 |      146.8% |                    68.1% |
| Incremental construction peak (bytes)     |            193790 |           198661 |      102.5% |                    97.5% |
| Bulk construction retained (bytes)        |            107927 |           158446 |      146.8% |                    68.1% |
| Bulk construction peak (bytes)            |            202462 |           272389 |      134.5% |                    74.3% |
| Parse retained (bytes)                    |            107927 |           158446 |      146.8% |                    68.1% |
| Parse peak (bytes)                        |            193957 |           198661 |      102.4% |                    97.6% |
| Serialize retained (bytes)                |             78935 |            78935 |      100.0% |                   100.0% |
| Serialize peak (bytes)                    |            132132 |           131572 |       99.6% |                   100.4% |

#### 128-byte keys, 2048 entries

| Metric                                    | nlohmann baseline | libjsonc ordered | Consumption | Performance / efficiency |
| ----------------------------------------- | ----------------: | ---------------: | ----------: | -----------------------: |
| Incremental construction (µs)             |          9127.850 |          318.600 |        3.5% |                  2865.0% |
| Bulk construction (µs)                    |         10053.450 |          381.400 |        3.8% |                  2635.9% |
| Parse (µs)                                |          9166.700 |          425.100 |        4.6% |                  2156.4% |
| Serialize (µs)                            |           482.400 |          271.750 |       56.3% |                   177.5% |
| Copy (µs)                                 |            72.150 |           79.600 |      110.3% |                    90.6% |
| Insert (ns/op)                            |            109242 |            55873 |       51.1% |                   195.5% |
| Erase (ns/op)                             |             49318 |            10562 |       21.4% |                   466.9% |
| Lookup hit sweep (µs)                     |          8451.900 |          188.650 |        2.2% |                  4480.2% |
| Lookup miss sweep (µs)                    |          7886.850 |          188.850 |        2.4% |                  4176.3% |
| Update sweep (µs)                         |          8616.200 |          203.050 |        2.4% |                  4243.4% |
| Iteration sweep (ns)                      |              4518 |             2228 |       49.3% |                   202.8% |
| Incremental construction retained (bytes) |            410087 |           590734 |      144.1% |                    69.4% |
| Incremental construction peak (bytes)     |            652766 |           679765 |      104.1% |                    96.0% |
| Bulk construction retained (bytes)        |            410087 |           590734 |      144.1% |                    69.4% |
| Bulk construction peak (bytes)            |            756790 |           974677 |      128.8% |                    77.6% |
| Parse retained (bytes)                    |            410087 |           590734 |      144.1% |                    69.4% |
| Parse peak (bytes)                        |            652933 |           679765 |      104.1% |                    96.1% |
| Serialize retained (bytes)                |            399443 |           399443 |      100.0% |                   100.0% |
| Serialize peak (bytes)                    |            666312 |           665752 |       99.9% |                   100.1% |

### Key-sorted objects

#### 8-byte keys, 16 entries

| Metric                                    | nlohmann baseline | libjsonc sorted | Consumption | Performance / efficiency |
| ----------------------------------------- | ----------------: | --------------: | ----------: | -----------------------: |
| Incremental construction (µs)             |             1.173 |           1.166 |       99.4% |                   100.6% |
| Bulk construction (µs)                    |             3.575 |           1.126 |       31.5% |                   317.5% |
| Parse (µs)                                |             2.716 |           1.887 |       69.5% |                   143.9% |
| Serialize (µs)                            |             0.792 |           0.576 |       72.7% |                   137.5% |
| Copy (µs)                                 |             0.787 |           0.695 |       88.3% |                   113.2% |
| Insert (ns/op)                            |                56 |              59 |      105.4% |                    94.9% |
| Erase (ns/op)                             |                65 |              40 |       61.5% |                   162.5% |
| Lookup hit sweep (µs)                     |             0.321 |           0.312 |       97.2% |                   102.9% |
| Lookup miss sweep (µs)                    |             0.282 |           0.253 |       89.7% |                   111.5% |
| Update sweep (µs)                         |             0.473 |           0.395 |       83.5% |                   119.7% |
| Iteration sweep (ns)                      |                93 |              35 |       37.6% |                   265.7% |
| Incremental construction retained (bytes) |              1376 |            1904 |      138.4% |                    72.3% |
| Incremental construction peak (bytes)     |              1376 |            1904 |      138.4% |                    72.3% |
| Bulk construction retained (bytes)        |              1376 |            1904 |      138.4% |                    72.3% |
| Bulk construction peak (bytes)            |              1616 |            1904 |      117.8% |                    84.9% |
| Parse retained (bytes)                    |              1376 |            1904 |      138.4% |                    72.3% |
| Parse peak (bytes)                        |              1401 |            1904 |      135.9% |                    73.6% |
| Serialize retained (bytes)                |               236 |             236 |      100.0% |                   100.0% |
| Serialize peak (bytes)                    |               954 |             394 |       41.3% |                   242.1% |

#### 8-byte keys, 512 entries

| Metric                                    | nlohmann baseline | libjsonc sorted | Consumption | Performance / efficiency |
| ----------------------------------------- | ----------------: | --------------: | ----------: | -----------------------: |
| Incremental construction (µs)             |            58.650 |          63.450 |      108.2% |                    92.4% |
| Bulk construction (µs)                    |           136.587 |          68.000 |       49.8% |                   200.9% |
| Parse (µs)                                |            89.962 |          69.025 |       76.7% |                   130.3% |
| Serialize (µs)                            |            17.162 |          14.600 |       85.1% |                   117.5% |
| Copy (µs)                                 |            21.237 |          17.462 |       82.2% |                   121.6% |
| Insert (ns/op)                            |               251 |             179 |       71.3% |                   140.2% |
| Erase (ns/op)                             |               373 |             215 |       57.6% |                   173.5% |
| Lookup hit sweep (µs)                     |            25.100 |          31.000 |      123.5% |                    81.0% |
| Lookup miss sweep (µs)                    |            19.725 |          35.675 |      180.9% |                    55.3% |
| Update sweep (µs)                         |            30.162 |          27.525 |       91.3% |                   109.6% |
| Iteration sweep (ns)                      |              3275 |            2010 |       61.4% |                   162.9% |
| Incremental construction retained (bytes) |             41056 |           57456 |      139.9% |                    71.5% |
| Incremental construction peak (bytes)     |             41056 |           57456 |      139.9% |                    71.5% |
| Bulk construction retained (bytes)        |             41056 |           57456 |      139.9% |                    71.5% |
| Bulk construction peak (bytes)            |             45264 |           57456 |      126.9% |                    78.8% |
| Parse retained (bytes)                    |             41056 |           57456 |      139.9% |                    71.5% |
| Parse peak (bytes)                        |             41081 |           57456 |      139.9% |                    71.5% |
| Serialize retained (bytes)                |              9059 |            9059 |      100.0% |                   100.0% |
| Serialize peak (bytes)                    |             15672 |           15112 |       96.4% |                   103.7% |

#### 8-byte keys, 2048 entries

| Metric                                    | nlohmann baseline | libjsonc sorted | Consumption | Performance / efficiency |
| ----------------------------------------- | ----------------: | --------------: | ----------: | -----------------------: |
| Incremental construction (µs)             |           278.100 |         260.300 |       93.6% |                   106.8% |
| Bulk construction (µs)                    |           578.150 |         311.500 |       53.9% |                   185.6% |
| Parse (µs)                                |           404.750 |         295.800 |       73.1% |                   136.8% |
| Serialize (µs)                            |            69.450 |          53.650 |       77.2% |                   129.5% |
| Copy (µs)                                 |            81.600 |          70.050 |       85.8% |                   116.5% |
| Insert (ns/op)                            |               218 |             359 |      164.7% |                    60.7% |
| Erase (ns/op)                             |               357 |             600 |      168.1% |                    59.5% |
| Lookup hit sweep (µs)                     |           130.300 |         163.900 |      125.8% |                    79.5% |
| Lookup miss sweep (µs)                    |            90.250 |         180.800 |      200.3% |                    49.9% |
| Update sweep (µs)                         |           142.950 |         131.500 |       92.0% |                   108.7% |
| Iteration sweep (ns)                      |             13196 |            8553 |       64.8% |                   154.3% |
| Incremental construction retained (bytes) |            163936 |          229488 |      140.0% |                    71.4% |
| Incremental construction peak (bytes)     |            163936 |          229488 |      140.0% |                    71.4% |
| Bulk construction retained (bytes)        |            163936 |          229488 |      140.0% |                    71.4% |
| Bulk construction peak (bytes)            |            180432 |          229488 |      127.2% |                    78.6% |
| Parse retained (bytes)                    |            163936 |          229488 |      140.0% |                    71.4% |
| Parse peak (bytes)                        |            163961 |          229488 |      140.0% |                    71.4% |
| Serialize retained (bytes)                |             45697 |           45697 |      100.0% |                   100.0% |
| Serialize peak (bytes)                    |             76735 |           76175 |       99.3% |                   100.7% |

#### 128-byte keys, 16 entries

| Metric                                    | nlohmann baseline | libjsonc sorted | Consumption | Performance / efficiency |
| ----------------------------------------- | ----------------: | --------------: | ----------: | -----------------------: |
| Incremental construction (µs)             |             1.685 |           1.591 |       94.4% |                   105.9% |
| Bulk construction (µs)                    |             3.878 |           2.147 |       55.4% |                   180.6% |
| Parse (µs)                                |             7.125 |           2.409 |       33.8% |                   295.8% |
| Serialize (µs)                            |             4.206 |           2.231 |       53.0% |                   188.5% |
| Copy (µs)                                 |             1.170 |           1.033 |       88.3% |                   113.3% |
| Insert (ns/op)                            |                89 |             140 |      157.3% |                    63.6% |
| Erase (ns/op)                             |                93 |              71 |       76.3% |                   131.0% |
| Lookup hit sweep (µs)                     |             0.440 |           0.411 |       93.4% |                   107.1% |
| Lookup miss sweep (µs)                    |             0.252 |           0.233 |       92.5% |                   108.2% |
| Update sweep (µs)                         |             0.888 |           0.536 |       60.4% |                   165.7% |
| Iteration sweep (ns)                      |               100 |              35 |       35.0% |                   285.7% |
| Incremental construction retained (bytes) |              3680 |            4208 |      114.3% |                    87.5% |
| Incremental construction peak (bytes)     |              3680 |            4208 |      114.3% |                    87.5% |
| Bulk construction retained (bytes)        |              3680 |            4208 |      114.3% |                    87.5% |
| Bulk construction peak (bytes)            |              3920 |            6512 |      166.1% |                    60.2% |
| Parse retained (bytes)                    |              3680 |            4208 |      114.3% |                    87.5% |
| Parse peak (bytes)                        |              3991 |            4208 |      105.4% |                    94.8% |
| Serialize retained (bytes)                |              3080 |            3080 |      100.0% |                   100.0% |
| Serialize peak (bytes)                    |              5694 |            5134 |       90.2% |                   110.9% |

#### 128-byte keys, 512 entries

| Metric                                    | nlohmann baseline | libjsonc sorted | Consumption | Performance / efficiency |
| ----------------------------------------- | ----------------: | --------------: | ----------: | -----------------------: |
| Incremental construction (µs)             |            85.762 |          96.237 |      112.2% |                    89.1% |
| Bulk construction (µs)                    |           159.737 |         111.587 |       69.9% |                   143.2% |
| Parse (µs)                                |           226.087 |          96.825 |       42.8% |                   233.5% |
| Serialize (µs)                            |           123.650 |          68.212 |       55.2% |                   181.3% |
| Copy (µs)                                 |            34.725 |          31.487 |       90.7% |                   110.3% |
| Insert (ns/op)                            |               309 |             323 |      104.5% |                    95.7% |
| Erase (ns/op)                             |               323 |             475 |      147.1% |                    68.0% |
| Lookup hit sweep (µs)                     |            36.437 |          46.162 |      126.7% |                    78.9% |
| Lookup miss sweep (µs)                    |            18.337 |          37.812 |      206.2% |                    48.5% |
| Update sweep (µs)                         |            54.937 |          38.837 |       70.7% |                   141.5% |
| Iteration sweep (ns)                      |              3317 |            2035 |       61.4% |                   163.0% |
| Incremental construction retained (bytes) |            114784 |          131184 |      114.3% |                    87.5% |
| Incremental construction peak (bytes)     |            114784 |          131184 |      114.3% |                    87.5% |
| Bulk construction retained (bytes)        |            114784 |          131184 |      114.3% |                    87.5% |
| Bulk construction peak (bytes)            |            118992 |          204912 |      172.2% |                    58.1% |
| Parse retained (bytes)                    |            114784 |          131184 |      114.3% |                    87.5% |
| Parse peak (bytes)                        |            115095 |          131184 |      114.0% |                    87.7% |
| Serialize retained (bytes)                |             78935 |           78935 |      100.0% |                   100.0% |
| Serialize peak (bytes)                    |            132132 |          131572 |       99.6% |                   100.4% |

#### 128-byte keys, 2048 entries

| Metric                                    | nlohmann baseline | libjsonc sorted | Consumption | Performance / efficiency |
| ----------------------------------------- | ----------------: | --------------: | ----------: | -----------------------: |
| Incremental construction (µs)             |           367.900 |         406.550 |      110.5% |                    90.5% |
| Bulk construction (µs)                    |           722.800 |         498.050 |       68.9% |                   145.1% |
| Parse (µs)                                |           866.400 |         431.850 |       49.8% |                   200.6% |
| Serialize (µs)                            |           497.800 |         270.900 |       54.4% |                   183.8% |
| Copy (µs)                                 |           138.250 |         134.400 |       97.2% |                   102.9% |
| Insert (ns/op)                            |               718 |             790 |      110.0% |                    90.9% |
| Erase (ns/op)                             |              1064 |            1504 |      141.4% |                    70.7% |
| Lookup hit sweep (µs)                     |           186.700 |         221.950 |      118.9% |                    84.1% |
| Lookup miss sweep (µs)                    |            84.800 |         181.300 |      213.8% |                    46.8% |
| Update sweep (µs)                         |           247.650 |         184.250 |       74.4% |                   134.4% |
| Iteration sweep (ns)                      |             13256 |            8462 |       63.8% |                   156.7% |
| Incremental construction retained (bytes) |            458848 |          524400 |      114.3% |                    87.5% |
| Incremental construction peak (bytes)     |            458848 |          524400 |      114.3% |                    87.5% |
| Bulk construction retained (bytes)        |            458848 |          524400 |      114.3% |                    87.5% |
| Bulk construction peak (bytes)            |            475344 |          819312 |      172.4% |                    58.0% |
| Parse retained (bytes)                    |            458848 |          524400 |      114.3% |                    87.5% |
| Parse peak (bytes)                        |            459159 |          524400 |      114.2% |                    87.6% |
| Serialize retained (bytes)                |            399443 |          399443 |      100.0% |                   100.0% |
| Serialize peak (bytes)                    |            666312 |          665752 |       99.9% |                   100.1% |

### Nested data

The input has an array of 32 records and nested objects, arrays, strings, booleans, null, signed integers and floating-point values.

#### Ordered objects

| Metric                          | nlohmann baseline | libjsonc ordered | Consumption | Performance / efficiency |
| ------------------------------- | ----------------: | ---------------: | ----------: | -----------------------: |
| Compact parse (µs)              |            48.982 |           29.305 |       59.8% |                   167.1% |
| Indented parse (µs)             |            52.859 |           34.628 |       65.5% |                   152.6% |
| Copy (µs)                       |            11.389 |            7.725 |       67.8% |                   147.4% |
| Serialize (µs)                  |             5.677 |            7.903 |      139.2% |                    71.8% |
| Compact parse retained (bytes)  |             14448 |            36224 |      250.7% |                    39.9% |
| Compact parse peak (bytes)      |             30407 |            36320 |      119.4% |                    83.7% |
| Indented parse retained (bytes) |             14448 |            36224 |      250.7% |                    39.9% |
| Indented parse peak (bytes)     |             30451 |            36320 |      119.3% |                    83.8% |
| Copy retained (bytes)           |             14448 |            33536 |      232.1% |                    43.1% |
| Copy peak (bytes)               |             14448 |            33536 |      232.1% |                    43.1% |
| Serialize retained (bytes)      |              2674 |             2674 |      100.0% |                   100.0% |
| Serialize peak (bytes)          |              5017 |             4457 |       88.8% |                   112.6% |

#### Key-sorted objects

| Metric                          | nlohmann baseline | libjsonc sorted | Consumption | Performance / efficiency |
| ------------------------------- | ----------------: | --------------: | ----------: | -----------------------: |
| Compact parse (µs)              |            37.605 |          53.804 |      143.1% |                    69.9% |
| Indented parse (µs)             |            42.529 |          59.733 |      140.5% |                    71.2% |
| Copy (µs)                       |            16.600 |           9.059 |       54.6% |                   183.2% |
| Serialize (µs)                  |             5.476 |           7.336 |      134.0% |                    74.6% |
| Compact parse retained (bytes)  |             23568 |           32160 |      136.5% |                    73.3% |
| Compact parse peak (bytes)      |             23639 |           56592 |      239.4% |                    41.8% |
| Indented parse retained (bytes) |             23568 |           32160 |      136.5% |                    73.3% |
| Indented parse peak (bytes)     |             23683 |           56592 |      239.0% |                    41.8% |
| Copy retained (bytes)           |             22896 |           31488 |      137.5% |                    72.7% |
| Copy peak (bytes)               |             22896 |           31488 |      137.5% |                    72.7% |
| Serialize retained (bytes)      |              2674 |            2674 |      100.0% |                   100.0% |
| Serialize peak (bytes)          |              5017 |            4457 |       88.8% |                   112.6% |


## Insertion-ordered object operations

These are separate measurements of `ordered_json::object_type`, without a
second backend baseline. Times are ns per entry except parse and serialize
(ns per object). Erase in order and shuffled erase average the whole deletion
sequence as the object shrinks; preparation is outside timing. Memory is the
requested heap during incremental construction; the 48-byte object itself is
excluded.

Column labels are entry count / key length in bytes.

| Metric                    |  16 / 8 |  512 / 8 |  2048 / 8 | 16 / 128 | 512 / 128 | 2048 / 128 |
| ------------------------- | ------: | -------: | --------: | -------: | --------: | ---------: |
| Insert (ns/entry)         |  113.67 |    73.22 |     73.13 |   155.96 |    216.38 |     164.63 |
| Lookup hit (ns/entry)     |    7.17 |    11.30 |     13.20 |    90.67 |    106.24 |     109.87 |
| Lookup miss (ns/entry)    |    6.99 |     6.14 |      9.34 |    87.45 |     96.04 |     110.45 |
| Update (ns/entry)         |   10.45 |    16.04 |     17.04 |    97.26 |    112.73 |     113.26 |
| Erase in order (ns/entry) |   41.92 |  1500.79 |   6561.69 |   146.44 |   1636.96 |    6574.91 |
| Erase shuffled (ns/entry) |   30.30 |  1389.09 |   6192.24 |   129.83 |   1524.31 |    6259.66 |
| Iterate (ns/entry)        |    0.27 |     0.26 |      0.37 |     0.25 |      0.26 |       0.37 |
| Serialize (ns/object)     |  631.25 | 12400.00 |  46750.00 |  2437.50 |  67825.00 |  288543.75 |
| Parse (ns/object)         | 1718.75 | 45037.50 | 190937.50 |  3275.00 | 102931.25 |  453937.50 |
| Retained (bytes)          |    2336 |    84718 |    295822 |     4640 |    158446 |     590734 |
| Peak (bytes)              |    3584 |   130261 |    449365 |     5600 |    198661 |     679765 |

### Capacity and operation position

Each copy is prepared before timing. The reserved case additionally calls
`reserve(count + 1)` before timing; the copied case is its 100% baseline.
Sorted `reserve` is a no-op. Sorted insertions use front, middle and back keys;
ordered insertions always append. Erase positions refer to object order.
The short single-operation measurements are particularly sensitive to noise.

#### 8-byte keys, 512 entries

##### sorted

| Operation (ns/op) | Copy baseline | Reserved | Consumption | Performance |
| ----------------- | ------------: | -------: | ----------: | ----------: |
| Insert front key  |        106.25 |   100.00 |       94.1% |      106.3% |
| Insert middle key |        128.13 |   121.88 |       95.1% |      105.1% |
| Insert back key   |        185.94 |   201.56 |      108.4% |       92.3% |
| Erase front       |        181.25 |   181.25 |      100.0% |      100.0% |
| Erase middle      |        206.25 |   198.44 |       96.2% |      103.9% |
| Erase back        |        240.63 |   234.38 |       97.4% |      102.7% |

##### ordered

| Operation (ns/op) | Copy baseline | Reserved | Consumption | Performance |
| ----------------- | ------------: | -------: | ----------: | ----------: |
| Insert front key  |       9001.56 |    21.88 |        0.2% |    41140.6% |
| Insert middle key |       9112.50 |    25.00 |        0.3% |    36450.0% |
| Insert back key   |       7189.06 |    32.81 |        0.5% |    21911.2% |
| Erase front       |       2118.75 |  2042.19 |       96.4% |      103.7% |
| Erase middle      |       1237.50 |  1248.44 |      100.9% |       99.1% |
| Erase back        |         14.06 |    15.63 |      111.2% |       90.0% |

#### 8-byte keys, 2048 entries

##### sorted

| Operation (ns/op) | Copy baseline | Reserved | Consumption | Performance |
| ----------------- | ------------: | -------: | ----------: | ----------: |
| Insert front key  |        378.13 |   289.06 |       76.4% |      130.8% |
| Insert middle key |        545.31 |   521.88 |       95.7% |      104.5% |
| Insert back key   |        485.94 |   446.88 |       92.0% |      108.7% |
| Erase front       |        607.81 |   490.63 |       80.7% |      123.9% |
| Erase middle      |        681.25 |   700.00 |      102.8% |       97.3% |
| Erase back        |        651.56 |   559.38 |       85.9% |      116.5% |

##### ordered

| Operation (ns/op) | Copy baseline | Reserved | Consumption | Performance |
| ----------------- | ------------: | -------: | ----------: | ----------: |
| Insert front key  |      39459.38 |    78.13 |        0.2% |    50504.8% |
| Insert middle key |      36692.19 |    67.19 |        0.2% |    54609.6% |
| Insert back key   |      37368.75 |    57.81 |        0.2% |    64640.6% |
| Erase front       |      12982.81 | 17237.50 |      132.8% |       75.3% |
| Erase middle      |       7417.19 |  9843.75 |      132.7% |       75.3% |
| Erase back        |         40.63 |    59.38 |      146.1% |       68.4% |

#### 128-byte keys, 512 entries

##### sorted

| Operation (ns/op) | Copy baseline | Reserved | Consumption | Performance |
| ----------------- | ------------: | -------: | ----------: | ----------: |
| Insert front key  |        165.63 |   153.13 |       92.5% |      108.2% |
| Insert middle key |        314.06 |   362.50 |      115.4% |       86.6% |
| Insert back key   |        237.50 |   248.44 |      104.6% |       95.6% |
| Erase front       |        357.81 |   359.38 |      100.4% |       99.6% |
| Erase middle      |        421.88 |   404.69 |       95.9% |      104.2% |
| Erase back        |        507.81 |   515.63 |      101.5% |       98.5% |

##### ordered

| Operation (ns/op) | Copy baseline | Reserved | Consumption | Performance |
| ----------------- | ------------: | -------: | ----------: | ----------: |
| Insert front key  |       3832.81 |    26.56 |        0.7% |    14430.8% |
| Insert middle key |       3985.94 |   146.88 |        3.7% |     2713.7% |
| Insert back key   |       3668.75 |    32.81 |        0.9% |    11181.8% |
| Erase front       |       2290.63 |  2323.44 |      101.4% |       98.6% |
| Erase middle      |       1407.81 |  1620.31 |      115.1% |       86.9% |
| Erase back        |        146.88 |   154.69 |      105.3% |       95.0% |

#### 128-byte keys, 2048 entries

##### sorted

| Operation (ns/op) | Copy baseline | Reserved | Consumption | Performance |
| ----------------- | ------------: | -------: | ----------: | ----------: |
| Insert front key  |        620.31 |   565.63 |       91.2% |      109.7% |
| Insert middle key |       1210.94 |  1279.69 |      105.7% |       94.6% |
| Insert back key   |       1026.56 |  1056.25 |      102.9% |       97.2% |
| Erase front       |       1532.81 |  1475.00 |       96.2% |      103.9% |
| Erase middle      |       2198.44 |  2082.81 |       94.7% |      105.6% |
| Erase back        |       2160.94 |  2018.75 |       93.4% |      107.0% |

##### ordered

| Operation (ns/op) | Copy baseline | Reserved | Consumption | Performance |
| ----------------- | ------------: | -------: | ----------: | ----------: |
| Insert front key  |      45223.44 |    90.63 |        0.2% |    49899.0% |
| Insert middle key |      35903.13 |   209.38 |        0.6% |    17147.4% |
| Insert back key   |      33203.13 |    85.94 |        0.3% |    38635.2% |
| Erase front       |      17365.63 | 15292.19 |       88.1% |      113.6% |
| Erase middle      |      11792.19 | 10526.56 |       89.3% |      112.0% |
| Erase back        |        357.81 |   373.44 |      104.4% |       95.8% |


## Reproducing

In VS Code CMake Tools, select an x64 MSVC Release configuration with
`JSONC_ENABLE_TEST=ON` and `JSONC_BUILD_JSON_COMPARISON_BENCHMARK=ON`.
The latter option uses CMake
FetchContent to obtain nlohmann/json 3.11.3 unless an existing source directory
is provided through `FETCHCONTENT_SOURCE_DIR_NLOHMANN_JSON`.

Build `libjsonc_backend_benchmark`, `libjsonc_backend_memory_benchmark`,
`libjsonc_backend_equivalence`, `libjsonc_json_comparison_timing` and
`libjsonc_json_comparison_memory`. Run the `libjsonc_ordered_operation_trace`
and `libjsonc_json_comparison` tests, then run each benchmark executable
serially three times. The comparison timing executable reports nanoseconds.
The ordered-object timing executable reports thousandths of a nanosecond.
