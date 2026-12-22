# headerphant

how do you eat an elephant? one byte at a time!

![horrible drawing of an elephant](images/elipant.png)

This repository contains skeleton headers for a personal C utility library. The idea is that if you build it out, you can use it to support the development of all your future programs. If you write it carefully and safely once, you'll make fewer mistakes in future programs.

You also learn a lot about how higher-level languages work under the hood. How does a queue work? A hash map? What about string classes?

If you're a beginner you **WILL** make mistakes, write code with memory issues and bugs throughout this exercise, but don't be discouraged. I would advise against using your first go in production; move fast, break things, make mistakes! The unit tests and Valgrind will be there to let you know. As you get better, you'll spot more mistakes in your own code.

This is a living repository, if there are any headers you think should be added please let me know! Feel free to make a PR if you think any API is incomplete or should be extended, or if you have an idea for a brand new header / API.

You might notice there is a minesweeper-style game called `potholez` under the `game/` directory. To encourage you to complete the exercises, if you implement the utilities correctly, this will compile to a playable terminal based game!

## How to start
You can start with any header file in the repository. In fact, you might notice as you go along that the utilities are not necessarily mutually exclusive - some of the simpler ones can be used to build the more complex ones.

The arena is the easiest to start with, and will get your head in the game regarding data as raw bytes.

Each data structure stores the latest operation's status in `err`. Check it
before calling another operation on the same object. Constructors return
`NULL` only if the base object cannot be allocated. If setup fails later,
they release any resources acquired during setup and return the object with
`err` set. Destroy any object you receive, even on failure.

Use `*_pinit` for caller-provided storage and `*_init` to allocate the base
object. With `*_destroy`, pass `false` for caller-provided storage or `true`
to free the base object too. Every `*_destroy` must do nothing when its
first argument is `NULL`, regardless of the other arguments.

Cleanup must also be safe on zero-initialized objects. With `free_self` set
to `false`, reset the object so you can destroy it again or reuse it. This
applies to individual fields in a CSV row too. Once you free the object
itself, never pass that pointer back to the destructor.

All of these will require **dynamic** memory allocation to pass the tests. If you are wanting to learn Embedded C, this is actually quite a different paradigm and a different way of thinking. You should complete these exercises anyway as it will build your familiarity with the C programming language.

### Rough Relative Difficulty
Below is a table showing every header, the approximate lines of code that my reference implementation is (to give you an idea of how big your solution might be) and how I'd classify the difficulty relative to the other headers.

| header | reference LOC | difficulty | reason |
| --- | --- | --- | --- |
| `arena.h` | 80 | `trivial` | pointer go up |
| `pool.h` | 110 | `easy` | a little bit of pointer maths |
| `fifo.h` | 130 | `easy` | circular buffer with extra steps |
| `linkedlist.h` | 250 | `easy` | grandma can do a linked list |
| `vector.h` | 150 | `medium` | shrinking/growing |
| `bloom.h` | 130 | `medium` | bit operations and kinda odd probability maths |
| `filez.h` | 240 | `medium*` | dynamic reading of lines, file pointers |
| `csv.h` | 200 | `med-hard^` | quote parsing, string tokenisation |
| `hashmap.h` | 210 | `hard` | hash collisions |
| `socket.h` | 270 | `nightmare` | lots to learn, client-server interactions, error handling |
| `stringz.h` | 400 | `nightmare` | off-by-ones, substrings, tokenising |

`*medium` with `stringz` complete, `hard` otherwise

`^med-hard` with `stringz` and `filez` complete, `nightmare` otherwise

A complete implementation is around 2200 LOC.
## Implementation Notes
I have already defined `enums` that represent the errors you might want to report through the API. The ones that are predefined are required since they are checked in the unit tests, but feel free to *extend* the errors if you want to report more state.

You will also note above every `typedef` for the data structure there is `@req` which describes the **required** `struct` members. They are required because they are checked in the unit tests. I **expect you to add more members** since you will often need to do internal bookkeeping beyond these fields, so don't treat the `@req` member list as "this is what my structure should contain no more no less" gospel.

## Ubuntu / WSL setup

On Ubuntu 24.04 or 26.04 LTS, install Git, GCC, Make and Valgrind:

```sh
sudo apt update
sudo apt install git build-essential valgrind
```

Clone the repository:

```sh
git clone https://github.com/hoff-dot-world/headerphant
cd headerphant
```

Once you've implemented `arena.h`, run `./test.sh arena` from the repository root.

For the optional [benchmarks](perfo/README.md), also install Python and Go:

```sh
sudo apt install python3 golang-go
```

On 64-bit Ubuntu 26.04, run `make bench` for all languages. Ubuntu 24.04 ships
G++ 13, but the C++ `stringz` benchmark needs G++ 15 or newer. To compare C,
Go and Python on 24.04, run:

```sh
make bench BENCH_ARGS="--language go --language python"
```

## Tests and Benchmarks
Each header file has a set of unit tests which will check to make sure it works properly. I would also run your implementation through `valgrind` (the `test.sh` already does this) to make sure you have no memory errors.

I built a reference implementation (with pretty standard optimisations, not doing anything crazy like intrinsics or SIMD) and benchmarked it against equivalent implementations in other programming languages. Check out the [benchmark results](#benchmark-results) or run `make bench` yourself and see if you can beat me!

Obviously the direct numbers are not directly comparable to mine (different computers) but you can compare percentages by running the benchmarks on your own machine, against your own implementation.

The skeletons use `static inline`. Keep it when you fill in the function bodies in each header. `#pragma once` handles repeated includes within a single `.c` file. `static` lets several `.c` files include the same header without duplicate definitions at link time. The compiler still decides whether to inline each call.

Depending on your implementation specifics it may be impossible to beat mine, or you could school it with no issue just because we use different techniques. Below are some rough specifics about my reference implementation so you don't compare apples to oranges.

| header | allocations | notes |
| --- | --- | --- |
| `arena.h` | fixed capacity | bump allocation |
| `pool.h` | fixed capacity | FIFO free list |
| `fifo.h` | doubles when full | circular buffer |
| `linkedlist.h` | doubles when full | pooled nodes |
| `vector.h` | doubles when full | halves at <=25% |
| `bloom.h` | fixed bitset | configurable probe count |
| `hashmap.h` | doubles above 75% | cached hashes |
| `stringz.h` | geometric growth | no SSO |
| `stringz.h` (concat/join) | exact-size buffer | bulk copies |
| `stringz.h` (split) | contiguous field headers | two passes |
| `stringz.h` (reject set) | stack storage | linear scan |
| `filez.h` | contiguous line headers | chunked reads |
| `csv.h` | preloaded lines | no quote handling |
| `socket.h` | caller-provided receive buffer | retries interrupted receives |

## Helpful YouTube Videos
I have many videos which will build the thought process required to complete these exercises. They mainly cover bit and byte manipulation and a pseudo-object-oriented style.

-- ["Building Type Agnostic C Libraries"](https://www.youtube.com/watch?v=sBlPPqhTfB8) - Probably the most relevant video to watch, I mean look at that title!

-- ["My Homies HATE MALLOC"](https://www.youtube.com/watch?v=lbfHkzESdJM) - Tips for memory allocation regarding performance, specifically with vectors

-- ["OOP in C lol"](https://www.youtube.com/watch?v=exFElu1cpH8) - Teaches the style of the headers, a `struct` that has `methods`. The inheritance section of the video is not relevant.

-- ["Pointer Tricks that Leveled Up my Programming"](https://www.youtube.com/watch?v=-q6slaYwZzw) - How to treat any data type as raw bytes

-- ["Memory Management WITHOUT an Operating System"](https://www.youtube.com/watch?v=Ct2GdRoPIfM) - Various memory management techniques like arenas and pools

## Relevant Sections from Beej's
If you're **BRAND NEW** to C, keep [Beej's Guide to C Programming](https://beej.us/guide/bgc/) handy while you work. You can jump straight to [your header](#by-header) and look up the basics as you go.

### All headers

| Sections |
| --- |
| [8 Structs](https://beej.us/guide/bgc/html/split/structs.html#structs) and [10 `typedef`](https://beej.us/guide/bgc/html/split/typedef-making-new-types.html#typedef-making-new-types) |
| [35 Incomplete Types](https://beej.us/guide/bgc/html/split/incomplete-types.html#incomplete-types) and [35.5 Completing Incomplete Types](https://beej.us/guide/bgc/html/split/incomplete-types.html#completing-incomplete-types) |
| [17.1 Includes and Function Prototypes](https://beej.us/guide/bgc/html/split/multifile-projects.html#includes-func-protos) |
| [22 Enumerated Types: `enum`](https://beej.us/guide/bgc/html/split/enumerated-types-enum.html#enumerated-types-enum) |
| [5.4 Passing Pointers as Arguments](https://beej.us/guide/bgc/html/split/pointers.html#ptpass) and [16.1.1 `const`](https://beej.us/guide/bgc/html/split/types-iv-qualifiers-and-specifiers.html#const) |
| [3.2.7 The `sizeof` Operator](https://beej.us/guide/bgc/html/split/variables-and-statements.html#sizeof-operator) and [5.7 `sizeof` and Pointers](https://beej.us/guide/bgc/html/split/pointers.html#sizeof-and-pointers) |
| [12.1 Allocating and Deallocating](https://beej.us/guide/bgc/html/split/manual-memory-allocation.html#allocating-and-deallocating-malloc-and-free) |
| [5.5 The `NULL` Pointer](https://beej.us/guide/bgc/html/split/pointers.html#the-null-pointer) and [12.2 Error Checking](https://beej.us/guide/bgc/html/split/manual-memory-allocation.html#error-checking) |

### By header

| Header | Sections |
| --- | --- |
| `arena.h` | [11.1.1 Adding to Pointers](https://beej.us/guide/bgc/html/split/pointers2.html#adding-to-pointers), [11.3 `void` Pointers](https://beej.us/guide/bgc/html/split/pointers2.html#void-pointers), [14.1 Signed and Unsigned Integers](https://beej.us/guide/bgc/html/split/types-ii-way-more-types.html#signed-and-unsigned-integers) |
| `pool.h` | [11.1.3 Subtracting Pointers](https://beej.us/guide/bgc/html/split/pointers2.html#subtracting-pointers), [41.2.2 `alignof` and `_Alignof`](https://beej.us/guide/bgc/html/split/function-specifiers-alignment-specifiersoperators.html#alignof-and-_alignof) |
| `fifo.h` | [3.2.1 Arithmetic](https://beej.us/guide/bgc/html/split/variables-and-statements.html#arithmetic), [6 Arrays](https://beej.us/guide/bgc/html/split/arrays.html#arrays), [23.2 Multibyte Values](https://beej.us/guide/bgc/html/split/pointers-iii-pointers-to-pointers-and-more.html#multibyte-values) |
| `linkedlist.h` | [12.3 Allocating Space for an Array](https://beej.us/guide/bgc/html/split/manual-memory-allocation.html#allocating-space-for-an-array), [23.1 Pointers to Pointers](https://beej.us/guide/bgc/html/split/pointers-iii-pointers-to-pointers-and-more.html#pointers-to-pointers) |
| `vector.h` | [11.3 `void` Pointers](https://beej.us/guide/bgc/html/split/pointers2.html#void-pointers), [12.5 Changing Allocated Size with `realloc()`](https://beej.us/guide/bgc/html/split/manual-memory-allocation.html#changing-allocated-size-with-realloc), [41.1.1 `inline` for Speed](https://beej.us/guide/bgc/html/split/function-specifiers-alignment-specifiersoperators.html#inline-for-speedmaybe) |
| `bloom.h` | [12.4 `calloc()`](https://beej.us/guide/bgc/html/split/manual-memory-allocation.html#an-alternative-calloc), [24 Bitwise Operations](https://beej.us/guide/bgc/html/split/bitwise-operations.html#bitwise-operations), [37 Fixed Width Integer Types](https://beej.us/guide/bgc/html/split/fixed-width-integer-types.html#fixed-width-integer-types) |
| `filez.h` | [9 File Input/Output](https://beej.us/guide/bgc/html/split/file-inputoutput.html#file-inputoutput), [9.3.1 Reading a Line at a Time](https://beej.us/guide/bgc/html/split/file-inputoutput.html#reading-a-line-at-a-time) |
| `csv.h` | [7 Strings](https://beej.us/guide/bgc/html/split/strings.html#strings), [8.5 Copying and Returning Structs](https://beej.us/guide/bgc/html/split/structs.html#copying-and-returning-structs), [31.5 Multi-level Cleanup](https://beej.us/guide/bgc/html/split/goto.html#multi-level-cleanup) |
| `hashmap.h` | [20.5 Padding Bytes](https://beej.us/guide/bgc/html/split/structs-ii-more-fun-with-structs.html#struct-padding-bytes), [23.2 Multibyte Values](https://beej.us/guide/bgc/html/split/pointers-iii-pointers-to-pointers-and-more.html#multibyte-values) |
| `socket.h` | [31.7 Restarting Interrupted System Calls](https://beej.us/guide/bgc/html/split/goto.html#restarting-interrupted-system-calls) |
| `stringz.h` | [7.6 String Termination](https://beej.us/guide/bgc/html/split/strings.html#string-termination), [14.2 Character Types](https://beej.us/guide/bgc/html/split/types-ii-way-more-types.html#character-types), [23.1 Pointers to Pointers](https://beej.us/guide/bgc/html/split/pointers-iii-pointers-to-pointers-and-more.html#pointers-to-pointers) |

For `socket.h`, see [Beej's Guide to Network Programming](https://beej.us/guide/bgnet/) for [byte order](https://beej.us/guide/bgnet/html/split/ip-addresses-structs-and-data-munging.html#byte-order), [socket system calls](https://beej.us/guide/bgnet/html/split/system-calls-or-bust.html#system-calls-or-bust) and [blocking vs nonblocking I/O](https://beej.us/guide/bgnet/html/split/slightly-advanced-techniques.html#blocking).

### Read if stuck

These sections include worked examples. Have a crack at the exercise first!

| Header | Example |
| --- | --- |
| `linkedlist.h` | [20.3 Self-Referential Structs](https://beej.us/guide/bgc/html/split/structs-ii-more-fun-with-structs.html#self-referential-structs) |
| `filez.h` | [12.5.1 Reading in Lines of Arbitrary Length](https://beej.us/guide/bgc/html/split/manual-memory-allocation.html#reading-in-lines-of-arbitrary-length) |

## Unit tests

Install Make, a C compiler and Valgrind. Run `./test.sh arena` to build and
test just `arena.h` under Memcheck. Replace `arena` with the name of the
exercise you're working on, without the `.h`.

Run `./test.sh` to build and test every `tests/test_*.c` in order.
The script stops at the first failure.
Build failures, failed tests, memory errors and any reported leaks fail the run.

Cross-language performance workloads: [perfo/README.md](perfo/README.md).

## Benchmark results

Run `make bench` to see how your results compare with mine on [the same workloads](perfo/README.md#workloads).

Each percentage uses the other language's [median time per operation](perfo/README.md#timing) as the baseline. Under Go, `-25%` means C took 25% less time than Go and `+25%` means 25% more. I ran these using an AMD Ryzen 9 5950X running Linux with GCC 16.2.1 (`-O2`), Go 1.27.4 and Python 3.14.10.

**NOTE:** As most experienced programmers know, it is very difficult to make realistic benchmarks between programming languages for various reasons. Take these with a grain of salt, and as a reference for how optimised your individual solution is compared to mine, and not as a "which language is fastest" result.

### `vector.h`

| Operation        |     C++ |      Go |  Python |
| ---------------- | ------: | ------: | ------: |
| `append`         |       % |       % |       - |
| `append-growing` |       % |       % |       - |
| `get`            |       % |       % |       % |
| `set`            |       % |       % |       % |
| `pop`            |       % |       % |       - |

### `hashmap.h`

| Operation        |     C++ |      Go |  Python |
| ---------------- | ------: | ------: | ------: |
| `insert`         |       % |       % |       - |
| `insert-growing` |       % |       % |       - |
| `get-hit`        |       % |       % |       % |
| `get-miss`       |       % |       % |       % |
| `delete`         |       % |       % |       % |

### `stringz.h`

| Operation        |     C++ |      Go |  Python |
| ---------------- | ------: | ------: | ------: |
| `compare`        |       % |       % |       % |
| `concat`         |       % |       % |       % |
| `find-byte`      |       % |       % |       % |
| `find-substring` |       % |       % |       % |
| `cspn`           |       % |       % |       % |
| `split`          |       % |       % |       % |
| `join`           |       % |       % |       % |

### `fifo.h`

| Operation        |     C++ |      Go |  Python |
| ---------------- | ------: | ------: | ------: |
| `push`           |       - |       % |       - |
| `push-growing`   |       - |       % |       - |
| `pop`            |       % |       % |       % |

### `linkedlist.h`

| Operation        |     C++ |      Go |  Python |
| ---------------- | ------: | ------: | ------: |
| `insert`         |       % |       - |       - |
| `search`         |       % |       % |       - |
| `remove`         |       % |       % |       - |

### `arena.h`

| Operation        |     C++ |      Go |  Python |
| ---------------- | ------: | ------: | ------: |
| `allocate`       |  -68.8% |       - |       - |
| `reset`          |  -21.1% |       - |       - |

### `pool.h`

| Operation        |     C++ |      Go |  Python |
| ---------------- | ------: | ------: | ------: |
| `release`        |  -62.1% |  -79.8% |       - |
| `reuse`          |  -90.1% |  -95.3% |       - |

### `filez.h`

| Operation        |     C++ |      Go |  Python |
| ---------------- | ------: | ------: | ------: |
| `read-line`      |       % |       % |       % |
| `read-all`       |       % |       % |       % |
| `write`          |       % |       % |       % |

### `csv.h`

| Operation        |     C++ |      Go |  Python |
| ---------------- | ------: | ------: | ------: |
| `parse`          |       - |       % |       % |
| `serialize`      |       - |       % |       % |

### `socket.h`

| Operation        |     C++ |      Go |  Python |
| ---------------- | ------: | ------: | ------: |
| `connect`        |       - |       % |       % |
| `latency`        |       - |       % |       % |
| `throughput`     |       - |       % |       % |
