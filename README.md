<h1 align="center">
    PocketRegex
</h1>

<p align="center">
    <b>Small, fast & portable<br>regular expressions, in a single C header</b>
    <br><br>
    <img src="https://img.shields.io/github/license/pocket-libs/pocket-regex?style=for-the-badge">
    <img src="https://img.shields.io/badge/language-C-6489E2.svg?style=for-the-badge" alt="Language"/>
    <a href="https://github.com/pocket-libs/pocket-regex/actions/workflows/ci.yml" style="text-decoration: none; display: inline-block;"><img src="https://img.shields.io/github/actions/workflow/status/pocket-libs/pocket-regex/ci.yml?branch=main&label=tests&style=for-the-badge" alt="Tests"/></a>
</p>

---

<!--ts-->

* [What does this library do?](#what-does-this-library-do)
* [How do I use it?](#how-do-i-use-it)
    * [Matching](#matching)
    * [Replacing](#replacing)
    * [Options](#options)
* [What's in it?](#whats-in-it)
* [How fast is it?](#how-fast-is-it)
* [Testing](#testing)
* [Limitations](#limitations)
* [License](#license)

<!--te-->

---

### What does this library do?

Perl's regular expressions - that is, PCRE's - with no dependencies whatsoever: just one header file you drop into your project.

Not a subset, either: lookaheads & lookbehinds (of any length), named groups, backreferences, atomic groups & possessive quantifiers, recursion, conditionals, inline flags, Unicode properties & scripts, case-insensitive matching for every alphabet. It finds the very same matches as PCRE2, for whatever both of them support - and it's (almost always) faster than its interpreter.

> [!TIP]
> If you can afford a JIT compiler - and the megabytes that come with it - PCRE2's is still the fastest around. If what you need is something small and portable, that you can just *bundle*, then you're in the right place. :wink:

### How do I use it?

Include it, and define `PR_IMPLEMENTATION` in exactly one `.c` file (or just compile `pocketregex.c`).

#### Matching

```c
#define PR_IMPLEMENTATION
#include "pocketregex.h"

pr_error err;
pr_regex *re = pr_compile("(?<user>\\w+)@(\\w+)", (size_t)-1, PR_CASELESS, &err);
if (!re) {
    printf("%s, at %zu\n", err.msg, err.offset);
    return;
}

pr_span m[3];                                       /* the whole match, then each group */
if (pr_match(re, text, len, 0, m, 3, 0) > 0)        /* the first one, from 0 on... */
    printf("%.*s\n", (int)(m[1].end - m[1].start), text + m[1].start);

pr_iter it = pr_begin(re, text, len);               /* ...or all of them */
while (pr_next(&it, m, 3) > 0)
    printf("%td-%td\n", m[0].start, m[0].end);

pr_free(re);
```

`pr_match` returns how many spans there are (that is: 1 + the groups), `PR_NONE` (0) if there's no match, or an error (< 0). A group that didn't take part is `(-1, -1)`. For names: `pr_group(re, "user", 4)`, `pr_name_count` & `pr_name`.

Nothing in a compiled pattern ever changes: use it from as many threads as you like.

#### Replacing

```c
size_t n;
char *s = pr_replace(re, text, len, "$2: ${user}", (size_t)-1, 0, &n);      /* malloc'ed: free() it */
```

`$1`, `${1}`, `$name`, `${name}`, `$0` (or `$&`) for all of it, and `$$` for a `$`. With `PR_ONCE`: only the first one; with `PR_VERBATIM`: the replacement as it is. And `pr_escape` turns any text into a pattern that matches just that.

#### Options

Compiling (or'ed together):

| | |
|---|---|
| `PR_CASELESS`, `PR_MULTILINE`, `PR_DOTALL`, `PR_EXTENDED`, `PR_EXTENDED_MORE`, `PR_NO_CAPTURE`, `PR_UNGREEDY`, `PR_DUPNAMES` | the same as `(?i)`, `(?m)`, `(?s)`, `(?x)`, `(?xx)`, `(?n)`, `(?U)`, `(?J)` |
| `PR_UCP` | `\w`, `\d`, `\s`, `\b` & `[:alpha:]`...: Unicode's, not just ASCII's (also: `(*UCP)`) |
| `PR_BYTES` | not UTF-8: each byte is a character |
| `PR_ANCHORED` | only where we start looking |
| `PR_DOLLAR_END` | `$`: not before a final line break |
| `PR_LITERAL` | no syntax: just that text |

Matching: `PR_AT_START`, `PR_NOT_EMPTY`, `PR_NOT_EMPTY_AT_START`, `PR_NOT_BOL`, `PR_NOT_EOL`.

At compile time: `PR_STATIC` (everything `static`), `PR_NO_SCRIPTS` (no `\p{Greek}` & co.: 10K less), `PR_MAX_NESTING` (default: 250), `PR_STEP_LIMIT` (default: 10,000,000), `PR_MALLOC`/`PR_REALLOC`/`PR_FREE`.

### What's in it?

| | |
|---|---|
| Characters | `.` `\N` `\n \r \t \f \e \a` `\x41` `\x{1F600}` `\N{U+1F600}` `\012` `\o{12}` `\cA` `\Q...\E` |
| Classes | `[a-z]` `[^...]` `[[:alpha:]]` `\d \w \s \h \v` (& `\D \W \S \H \V`) `\R` |
| Unicode | `\p{Lu}` `\pL` `\P{L}` `\p{^L}` `\p{L&}` `\p{Greek}` `\p{sc=Grek}` (Unicode 16) |
| How many | `*` `+` `?` `{n}` `{n,}` `{n,m}` - greedy, lazy (`*?`) or possessive (`*+`) |
| Groups | `(...)` `(?:...)` `(?<name>...)` `(?'name'...)` `(?P<name>...)` `(?\|...)` `(?>...)` |
| Where | `^` `$` `\A` `\z` `\Z` `\G` `\b` `\B` `\K` `(?=...)` `(?!...)` `(?<=...)` `(?<!...)` |
| Back | `\1` `\g{1}` `\g{-1}` `\k<name>` `\k'name'` `\k{name}` `(?P=name)` |
| Again | `(?R)` `(?1)` `(?-1)` `(?+1)` `(?&name)` `(?P>name)` `\g<name>` |
| If | `(?(1)...\|...)` `(?(<name>)...)` `(?(R)...)` `(?(?=...)...)` `(?(DEFINE)...)` |
| Flags & co. | `(?i)` `(?i-m:...)` `(?^:...)` `(?#...)` `(*FAIL)` `(*COMMIT)` `(*PRUNE)` `(*SKIP)` |

- **The matcher** goes back & tries again, as Perl's does - but without recursion: a long text won't use up the stack. And before trying anything, it has a look at the next byte: most of what couldn't possibly work is never tried, and what can't be otherwise (`\d+` before a `-`) isn't remembered.
- **Where to look:** a pattern that starts with some text, or can only start with certain bytes, skips straight to them.
- **No catastrophes:** patterns that take others forever - `^(a+)+$` - don't. Once it's been at it for a while, it writes down what has already failed (one bit for each place & instruction), so nothing is tried twice. Where that's not possible - with backreferences, lookarounds, atomic groups or recursion - it gives up after `PR_STEP_LIMIT` steps, with `PR_ELIMIT`.

### How fast is it?

Every match in 5 MB of text, in ms, on an x86-64 Mac - next to PCRE2 10.49 (`make bench-pcre2`: more of them):

| pattern | PocketRegex | PCRE2 | PCRE2, with its JIT |
|---|---:|---:|---:|
| `Sherlock` | **0.5** | 1.4 | 0.5 |
| `(?i)Sherlock` | **12.5** | 12.8 | 7.8 |
| `[a-z]+ing` | **50** | 252 | 17 |
| `\w+` | **62** | 98 | 46 |
| `[^\n]*\n` | **11** | 15 | 7 |
| `\d{4}-\d{2}-\d{2}` | **12** | 11 | 0.4 |
| `[\w.+-]+@[\w-]+\.[\w.-]+` | **44** | 172 | 20 |
| `https?://[^\s/]+(/\S*)?` | **0.8** | 14 | 0.6 |
| `(?m)^.*Holmes.*$` | **11** | 95 | 6 |
| `([A-Za-z]awyer\|[A-Za-z]olmes)\s` | **163** | 249 | 30 |
| `(\w+)\s+\1\b` | **219** | 311 | 54 |
| `(?<=the )\w+` | **88** | 195 | 37 |
| `\w+(?= Holmes)` | **97** | 377 | 28 |
| `\p{Lu}\p{Ll}+` | **10** | 155 | 21 |

So: overall, about 2.5 times as fast as PCRE2 without its JIT - and slower than with it, as one would expect: usually 1 to 5 times (but `\d{4}-...`: 30). And `^(a+)+$`, on 40,000 `a`s and a `!`: half a second, to say no.

With everything in it, it takes 93K (62K without the scripts, with `-Os`).

### Testing

```sh
make test               # everything below
                        #   api:  the API, the syntax, what's wrong & where, what takes others forever (ASan + UBSan)
                        #   cxx:  the same, built as C++
                        #   fuzz: garbage, as patterns & as text (ASan + UBSan; ROUNDS=...)
make compare            # every match & every group, next to PCRE2's: on random patterns (& on its own tests: FILES=...)
make bench              # how fast (FILES=...: on your own text); bench-pcre2: next to PCRE2
make tables             # the Unicode tables in the header, generated again
```

Every push is tested on Linux (amd64 & arm64, GCC & Clang), macOS (arm64 & Intel), Windows (MinGW, and MSVC on amd64 & arm64) and 32-bit Linux.

From PCRE2's own tests (`testinput1` & `testinput4`), all 3,508 subjects of the patterns it supports give the same matches & groups - and so do 8 million random pattern/text pairs. (With two of PCRE2's optimizations turned off: with them, version 10.49 misses a few. For example, `b{0,3}(?:1){0,3}+b` doesn't match `bb`.)

### Limitations

- No JIT, and no partial matching or streaming: the whole text has to be in memory
- UTF-8 (or plain bytes), but not UTF-16 or UTF-32. Bytes that aren't valid UTF-8 are fine: each of them is a character of its own - that only `.`, `[^...]`, `\W` & the like match
- Not there: `\X`, `\C`, `(*THEN)`, `(*ACCEPT)`, `(*MARK)` & verbs with a name, callouts, returned captures from recursion
- Properties: categories & scripts (`\p{Greek}` is the script itself, not its extensions) - but not `\p{Alphabetic}`, `\p{Emoji}`, `\p{Bidi_Class:...}` & so on
- Letters that turn into more than one (`ß` & `SS`) only match themselves, whatever their case - as in PCRE
- `\n` is the one & only line break, for `^`, `$` & `.` (use `\R` for any of them)

> [!IMPORTANT]
> For anything else, have a look at the [open issues](https://github.com/pocket-libs/pocket-regex/issues) - or open a new one!

---

### License

MIT License
Copyright (c) 2026 Yanis Zafirópulos

Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files (the "Software"), to
deal in the Software without restriction, including without limitation the
rights to use, copy, modify, merge, publish, distribute, sublicense, and/or
sell copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in
all copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING
FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS
IN THE SOFTWARE.
