/* How fast is it? Every match of some patterns, in a few MB of text
 *
 *     bench [file]        (default: a text it makes up)
 *
 * With -DWITH_PCRE2 (& -lpcre2-8): next to PCRE2's - both ways: interpreted & JIT
 */
#define PR_IMPLEMENTATION
#include "../pocketregex.h"
#include <stdio.h>
#include <time.h>
#ifdef WITH_PCRE2
#define PCRE2_CODE_UNIT_WIDTH 8
#include <pcre2.h>
#endif

static double now(void) { return (double)clock() / CLOCKS_PER_SEC; }

static uint32_t r = 12345;
static uint32_t NEXT(uint32_t k) { r ^= r << 13; r ^= r >> 17; r ^= r << 5; return r % k; }

static char *make(size_t want, size_t *len) {
    static const char *words[] = {"the","of","and","a","to","in","he","have","it","that","for","they","I","with","as","not","on","she","at","by","this","we",
        "you","do","but","from","or","which","one","would","all","will","there","say","who","make","when","can","more","if","no","man","out","other","so","what",
        "time","up","go","about","than","into","could","state","only","new","year","some","take","come","these","know","see","use","get","like","then","first",
        "Sherlock","Holmes","Watson","Baker","Street","window","Huck","Sawyer","Tom","river","watching","something","Zürich","café","naïve","Αθήνα","λόγος","Москва"};
    char *s = (char *)malloc(want + 200);
    size_t n = 0;
    int word = 0;
    while (n < want) {
        uint32_t k = NEXT(1000);
        if (k < 3) n += (size_t)snprintf(s + n, 100, "user%u.name@mail%u.example.com", NEXT(1000), NEXT(100));
        else if (k < 6) n += (size_t)snprintf(s + n, 100, "%04u-%02u-%02u", 1900 + NEXT(200), 1 + NEXT(12), 1 + NEXT(28));
        else if (k < 9) n += (size_t)snprintf(s + n, 100, "https://www.site%u.org/some/page?id=%u&x=1", NEXT(500), NEXT(9999));
        else if (k < 12) n += (size_t)snprintf(s + n, 100, "%u.%u.%u.%u", NEXT(256), NEXT(256), NEXT(256), NEXT(256));
        else if (k < 20) n += (size_t)snprintf(s + n, 100, "\"some %s, quoted\"", words[NEXT(sizeof words / sizeof *words)]);
        else if (k < 40) n += (size_t)snprintf(s + n, 100, "%u", NEXT(100000));
        else { uint32_t w = NEXT(100) < 70 ? NEXT(40) : NEXT(sizeof words / sizeof *words); n += (size_t)snprintf(s + n, 100, "%s", words[w]); }
        if (++word % 12 == 0) s[n++] = '\n'; else { if (NEXT(12) == 0) s[n++] = ','; s[n++] = ' '; }
    }
    s[n] = 0;
    *len = n;
    return s;
}

int main(int argc, char **argv) {
    static const char *patterns[] = {
        "Sherlock", "(?i)Sherlock", "Sherlock|Holmes|Watson", "Huck[a-zA-Z]+|Saw[a-zA-Z]+", "[a-z]+ing", "\\b\\w+ing\\b", "\\w+", "\\s+", "[^\\n]*\\n",
        "\\d{4}-\\d{2}-\\d{2}", "(\\d+)\\.(\\d+)\\.(\\d+)\\.(\\d+)", "[\\w.+-]+@[\\w-]+\\.[\\w.-]+", "https?://[^\\s/]+(/\\S*)?", "\"[^\"]*\"", "\".*?\"",
        "^.*Holmes.*$", "(?m)^.*Holmes.*$", "Tom.{10,25}river|river.{10,25}Tom", "([A-Za-z]awyer|[A-Za-z]olmes)\\s", "(\\w+)\\s+\\1\\b", "(?<=the )\\w+", "\\w+(?= Holmes)",
        "\\p{Greek}+", "\\p{Lu}\\p{Ll}+", "(?:(?:a|t|s)[a-z]*\\s){3}", "zzz\\d" };
    size_t len, i;
    char *text;
    double all = 0;
    if (argc > 1) {
        FILE *f = fopen(argv[1], "rb");
        if (!f) return 1;
        fseek(f, 0, SEEK_END);
        len = (size_t)ftell(f);
        rewind(f);
        text = (char *)malloc(len + 1);
        len = fread(text, 1, len, f);
        text[len] = 0;
        fclose(f);
    } else text = make(5000000, &len);
    printf("%.1f MB of text                          matches      ms", (double)len / 1e6);
#ifdef WITH_PCRE2
    printf("   PCRE2    (JIT)");
#endif
    printf("\n");
    for (i = 0; i < sizeof patterns / sizeof *patterns; i++) {
        pr_regex *re = pr_compile(patterns[i], (size_t)-1, 0, NULL);
        double best = 1e9;
        long count = 0;
        int round, n;
        for (round = 0; round < 3; round++) {
            double t = now();
            pr_iter it = pr_begin(re, text, len);
            pr_span m[8];
            for (count = 0; (n = pr_next(&it, m, 8)) > 0; ) count++;
            t = now() - t;
            if (t < best) best = t;
            if (n < 0) printf("(error %d)\n", n);
        }
        all += best;
        printf("%-38s %9ld %7.1f", patterns[i], count, best * 1000);
        pr_free(re);
#ifdef WITH_PCRE2
        {
            int jit, err;
            PCRE2_SIZE at;
            for (jit = 0; jit < 2; jit++) {
                pcre2_code *t = pcre2_compile((PCRE2_SPTR)patterns[i], PCRE2_ZERO_TERMINATED, PCRE2_UTF, &err, &at, NULL);
                pcre2_match_data *d = pcre2_match_data_create_from_pattern(t, NULL);
                PCRE2_SIZE *v = pcre2_get_ovector_pointer(d);
                if (jit) pcre2_jit_compile(t, PCRE2_JIT_COMPLETE);
                best = 1e9;
                for (round = 0; round < 3; round++) {
                    double b = now();
                    PCRE2_SIZE from = 0;
                    long k = 0;
                    while (pcre2_match(t, (PCRE2_SPTR)text, len, from, PCRE2_NO_UTF_CHECK, d, NULL) > 0) {
                        k++;
                        from = v[1] > v[0] ? v[1] : v[1] + 1;
                        if (from > len) break;
                    }
                    b = now() - b;
                    if (b < best) best = b;
                    if (round == 0 && !jit && k != count) printf(" (they: %ld)", k);
                }
                printf(" %7.1f", best * 1000);
                pcre2_match_data_free(d);
                pcre2_code_free(t);
            }
        }
#endif
        printf("\n");
        fflush(stdout);
    }
    printf("all of them: %.0f ms\n", all * 1000);
    /* (& the one that takes others forever) */
    {
        char a[40001];
        pr_regex *re = pr_compile("^(a+)+$", (size_t)-1, 0, NULL);
        double t = now();
        int n;
        memset(a, 'a', 40000);
        a[40000] = '!';
        n = pr_test(re, a, 40001);
        printf("^(a+)+$ on 40000 a's & a !: %s, %.1f ms\n", n == 0 ? "no" : "?", (now() - t) * 1000);
        pr_free(re);
    }
    free(text);
    return 0;
}
