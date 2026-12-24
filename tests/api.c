/* The API, as in the README - & what's easy to get wrong. (Also compiled as C++) */
#include "../pocketregex.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int checks, bad;
#define CHECK(x) do { checks++; if (!(x)) { bad++; printf("line %d: %s\n", __LINE__, #x); } } while (0)
#define ALL ((size_t)-1)

/* every match, with its groups: "0-3(1-2) ..." */
static const char *every(const char *pattern, unsigned flags, const char *text) {
    static char out[4096];
    pr_error err;
    pr_regex *re = pr_compile(pattern, ALL, flags, &err);
    pr_iter it;
    pr_span m[20];
    int n, i, o = 0;
    if (!re) { snprintf(out, sizeof out, "error at %d", (int)err.offset); return out; }
    out[0] = 0;
    it = pr_begin(re, text, ALL);
    while ((n = pr_next(&it, m, 20)) > 0)
        for (i = 0; i < n && o < 4000; i++) {
            if (!i) o += snprintf(out + o, sizeof out - (size_t)o, "%s%d-%d", o ? " " : "", (int)m[0].start, (int)m[0].end);
            else if (m[i].start < 0) o += snprintf(out + o, sizeof out - (size_t)o, "()");
            else o += snprintf(out + o, sizeof out - (size_t)o, "(%.*s)", (int)(m[i].end - m[i].start), text + m[i].start);
        }
    if (n < 0) snprintf(out, sizeof out, "error %d", n);
    pr_free(re);
    return out;
}
static int is(const char *pattern, unsigned flags, const char *text, const char *want, int line) {
    const char *got = every(pattern, flags, text);
    checks++;
    if (!strcmp(got, want)) return 1;
    bad++;
    printf("line %d: /%s/ on \"%s\": %s - not %s\n", line, pattern, text, got, want);
    return 0;
}
#define IS(p, f, t, w) is(p, f, t, w, __LINE__)
static void replaced(const char *pattern, const char *text, const char *with, unsigned flags, const char *want, int line) {
    pr_regex *re = pr_compile(pattern, ALL, 0, NULL);
    size_t n = 0;
    char *s = re ? pr_replace(re, text, ALL, with, ALL, flags, &n) : NULL;
    checks++;
    if (!s || strcmp(s, want) || n != strlen(want)) { bad++; printf("line %d: %s - not %s\n", line, s ? s : "(nothing)", want); }
    free(s);
    pr_free(re);
}
#define REPLACED(p, t, w, f, r) replaced(p, t, w, f, r, __LINE__)

int main(void) {
    pr_error err;
    pr_regex *re;
    pr_span m[4];
    char *s, *big;
    size_t n, i;
    int g;

    /* the basics */
    IS("b+", 0, "abbcb", "1-3 4-5");
    IS("(\\w+)@(\\w+)", 0, "me@home, you@work", "0-7(me)(home) 9-17(you)(work)");
    IS("(a)|(b)", 0, "ab", "0-1(a)() 1-2()(b)");
    IS("x*", 0, "axb", "0-0 1-2 2-2 3-3");
    IS("", 0, "ab", "0-0 1-1 2-2");
    IS("a.c", 0, "a\nc abc", "4-7");
    IS("a.c", PR_DOTALL, "a\nc", "0-3");
    IS("^b", 0, "a\nb", "");
    IS("^b$", PR_MULTILINE, "a\nb\nc", "2-3");
    IS("a$", 0, "a\n", "0-1");
    IS("a$", PR_DOLLAR_END, "a\n", "");
    IS("a b # c\n c", PR_EXTENDED, "abc", "0-3");
    IS("a.*c", PR_UNGREEDY, "abcbc", "0-3");
    IS("(a)(?<x>b)", PR_NO_CAPTURE, "ab", "0-2(b)");
    IS("a.b", PR_LITERAL, "axb a.b", "4-7");
    IS("b", PR_ANCHORED, "ab", "");
    /* UTF-8 */
    IS("É+", PR_CASELESS, "xéÉ", "1-5");
    IS(".", 0, "aé日😀", "0-1 1-3 3-6 6-10");
    IS("[à-ü]+", 0, "çé!", "0-4");
    IS("\\p{Greek}+", 0, "abc λόγος", "4-14");
    IS("\\p{Lu}\\p{Ll}+", 0, "Él È Ça", "0-3 7-10");
    IS("\\w+", 0, "aé", "0-1");
    IS("\\w+", PR_UCP, "aé", "0-3");
    IS("[^a]", 0, "a\xFF", "1-2");
    IS("\xE9", PR_BYTES, "\xE9", "0-1");
    IS("ß", PR_CASELESS, "ẞ", "0-3");
    IS("σ+", PR_CASELESS, "Σσς", "0-6");
    /* looking around, going back, & the rest of Perl's */
    IS("(?<=\\$)\\d+(?!\\d|%)", 0, "$12 $34%", "1-3");
    IS("(?<!a|bc)d", 0, "ad bcd cd", "8-9");
    IS("(\\w)\\1", 0, "aabccd", "0-2(a) 3-5(c)");
    IS("(?<q>['\"]).*?\\k<q>", 0, "'a\"' \"b\"", "0-4(') 5-8(\")");
    IS("(?>a+)b", 0, "aaab", "0-4");
    IS("a++a", 0, "aaa", "");
    IS("\\((?:[^()]|(?R))*\\)", 0, "x(a(b)c)(", "1-8");
    IS("(?(DEFINE)(?<n>\\d+))(?&n)-(?&n)", 0, "12-34", "0-5()");
    IS("(<)?a(?(1)>)", 0, "<a> a", "0-3(<) 4-5()");
    IS("(?|a(b)|c(d))", 0, "abcd", "0-2(b) 2-4(d)");
    IS("a\\Kb", 0, "ab", "1-2");
    /* (...in a lookbehind: each one once, & then further on) */
    IS("(?<=\\Ka)", 0, "aaba", "0-1 1-2 3-4");
    IS("(?<=\\Ka)|b", 0, "ab", "0-1 1-2");
    REPLACED("(?<=\\Ka)", "aba", "-", 0, "-b-");
    /* (a run at the start of a loop: what the 2nd time around says is not about the 1st) */
    IS("(?:\\w+-\\w-)+!", 0, "a-b-c-!", "2-7");
    IS("(?:a+b)+c", 0, "aabxaababc", "4-10");
    IS("(\\w+,)+;", 0, "a,b;c,d,;", "4-9(d,)");
    IS("(?i)a(?-i)b", 0, "Ab AB", "0-2");
    IS("[[:alpha:]]+|[[:^alpha:]]", 0, "ab1", "0-2 2-3");
    IS("\\bfoo\\b", 0, "foo food", "0-3");
    IS("a{2,3}|a{,2}", 0, "aaaa", "0-3");
    IS("\\Qa.b\\E+", 0, "a.bb", "0-4");
    IS("\\x41\\x{42}\\103\\o{104}\\N{U+45}", 0, "ABCDE", "0-5");
    /* what's wrong with it, & where */
    IS("a(b", 0, "", "error at 3");
    IS("ab)", 0, "", "error at 2");
    IS("[a", 0, "", "error at 0");
    IS("a|*", 0, "", "error at 2");
    IS("*a", 0, "", "error at 0");
    IS("[z-a]", 0, "", "error at 2");
    IS("(?<a>x)(?<a>y)", 0, "", "error at 12");
    CHECK(!pr_compile("\\p{Nope}", ALL, 0, &err) && err.msg);
    CHECK(!pr_compile("(?&x)", ALL, 0, NULL));
    CHECK(!pr_compile("\\2(a)", ALL, 0, NULL));

    /* names */
    re = pr_compile("(?<year>\\d{4})-(?<month>\\d\\d)", ALL, 0, &err);
    CHECK(re && !err.msg);
    CHECK(pr_group_count(re) == 2 && pr_name_count(re) == 2);
    CHECK(!strcmp(pr_name(re, 1, &g), "month") && g == 2);
    CHECK(pr_group(re, "year", ALL) == 1 && pr_group(re, "yea", ALL) == -1 && pr_group(re, "yearly", 4) == 1);
    CHECK(!pr_name(re, 2, &g));
    CHECK(pr_match(re, "on 2026-12", 10, 0, m, 4, 0) == 3 && m[1].start == 3 && m[2].end == 10);
    CHECK(pr_match(re, "on 2026-12", 10, 0, m, 1, 0) == 3);
    CHECK(pr_match(re, "on 2026-12", 10, 0, m, 4, PR_AT_START) == 0);
    CHECK(pr_match(re, "on 2026-12", 10, 3, m, 4, PR_AT_START) == 3);
    CHECK(pr_match(re, "on 2026-12", 10, 4, m, 4, 0) == 0);
    CHECK(pr_match(re, "on 2026-12", 10, 11, m, 4, 0) == 0);
    CHECK(pr_test(re, "2026-12", ALL) == 1 && pr_test(re, "2026", ALL) == 0);
    pr_free(re);
    re = pr_compile("^a*$", ALL, 0, NULL);
    CHECK(pr_match(re, "", 0, 0, m, 4, 0) == 1);
    CHECK(pr_match(re, "", 0, 0, m, 4, PR_NOT_EMPTY) == 0);
    CHECK(pr_match(re, "a", 1, 0, m, 4, PR_NOT_BOL) == 0);
    CHECK(pr_match(re, "a", 1, 0, m, 4, PR_NOT_EOL) == 0);
    pr_free(re);
    pr_free(NULL);

    /* replacing */
    REPLACED("(\\w+) (\\w+)", "hello world", "$2 $1", 0, "world hello");
    REPLACED("(?<a>\\w)(\\w)?", "ab c", "<${a}|$2|$0|$$|$x|$9>", 0, "<a|b|ab|$|$x|$9> <c||c|$|$x|$9>");
    REPLACED("a", "aaa", "b", PR_ONCE, "baa");
    REPLACED("a", "aXa", "$0", PR_VERBATIM, "$0X$0");
    REPLACED("x*", "abc", "-", 0, "-a-b-c-");
    REPLACED("z", "abc", "-", 0, "abc");
    REPLACED("(a)", "a", "${1}0 $1", 0, "a0 a");
    s = pr_escape("a.b*[c] \n#", ALL, &n);
    re = pr_compile(s, n, PR_EXTENDED, NULL);
    CHECK(re && pr_match(re, "a.b*[c] \n#", ALL, 0, m, 1, 0) == 1 && m[0].end == 10);
    pr_free(re);
    free(s);

    /* a NUL's just another character */
    re = pr_compile("a\0b", 3, 0, NULL);
    CHECK(re && pr_match(re, "xa\0b", 4, 0, m, 1, 0) == 1 && m[0].start == 1);
    pr_free(re);

    /* what takes others forever, or all of the stack */
    big = (char *)malloc(200001);
    memset(big, 'a', 200000);
    big[200000] = 0;
    {
        static const char *slow[] = { "^(a+)+$", "^(a|aa)+$", "(a*)*b", "^(a|a)*$", "(.*)*x", "^(?:a?){50}a{50}b" };
        for (i = 0; i < sizeof slow / sizeof *slow; i++) {
            re = pr_compile(slow[i], ALL, 0, NULL);
            big[3000] = '!';
            CHECK(re && pr_match(re, big, 3001, 0, m, 4, 0) == 0);
            big[3000] = 'a';
            pr_free(re);
        }
    }
    re = pr_compile("(?:a|b)*", ALL, 0, NULL);
    CHECK(pr_match(re, big, 200000, 0, m, 1, 0) == 1 && m[0].end == 200000);
    pr_free(re);
    re = pr_compile("(a+)+\\1b", ALL, 0, NULL);
    CHECK(pr_match(re, big, 200, 0, m, 1, 0) == PR_ELIMIT);
    pr_free(re);
    re = pr_compile("(?:a(?R)?)", ALL, 0, NULL);
    g = pr_match(re, big, 200000, 0, m, 1, 0);
    CHECK(g == 1 || g == PR_ELIMIT);
    pr_free(re);
    for (i = 0; i < 100000; i++) big[i] = '(';
    CHECK(!pr_compile(big, 200000, 0, &err));
    for (i = 0; i < 200000; i++) big[i] = i % 4 == 3 ? '|' : "abcdefghij"[(i * 7 + i / 40) % 10];
    re = pr_compile(big, 199999, 0, &err);
    CHECK(re && pr_test(re, "zzz", 3) == 0);
    pr_free(re);
    CHECK(!pr_compile("(?:(?:a{60000}b){60000}c){60000}", ALL, 0, &err));
    /* (nothing, however many times: right away) */
    re = pr_compile("(?:(?:(?:){65535}){65535}){65535}a", ALL, 0, &err);
    CHECK(re && pr_test(re, "a", 1) == 1);
    pr_free(re);
    /* (repetitions of repetitions: some, but not as many as anyone likes) */
    big[0] = 'a';
    for (i = 0; i < 60000; i++) memcpy(big + 1 + 3 * i, "{1}", 3);
    CHECK(!pr_compile(big, 1 + 3 * 60000, 0, &err) && strstr(err.msg, "too many repetitions"));
    re = pr_compile(big, 1 + 3 * 100, 0, &err);
    CHECK(re && pr_test(re, "a", 1) == 1);
    pr_free(re);
    free(big);

    printf("%d checks, %d wrong\n", checks, bad);
    return bad != 0;
}
