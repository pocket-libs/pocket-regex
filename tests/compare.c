/* PocketRegex against PCRE2 (linked with -lpcre2-8): every match of every pattern, side by side
 *
 *     compare file...             PCRE2's own testinput files: /pattern/flags, then its subjects
 *     compare -r [count] [seed]   random patterns, on random texts
 *     compare -u [count] [seed]   ...the same, with UTF-8
 *
 * (PCRE2_NO_AUTO_POSSESS, PCRE2_NO_START_OPTIMIZE: 10.49, without them, misses some:
 * b{0,3}(?:1){0,3}+b on "bb", ((?=a)){0} on "b")
 */
#define PCRE2_CODE_UNIT_WIDTH 8
#include <pcre2.h>
#include <stdio.h>
#define PR_IMPLEMENTATION
#include "../pocketregex.h"

static long tried, same, refused, theirs, limits;
static int verbose;

static void show(const char *what, const char *s, size_t n) {
    size_t i;
    printf("%s", what);
    for (i = 0; i < n; i++) if ((unsigned char)s[i] < 32 || s[i] == 127) printf("\\x%02x", (unsigned char)s[i]); else putchar(s[i]);
    putchar('\n');
}
/* every match: as text */
static int ours(const pr_regex *re, const char *s, size_t n, char *out) {
    pr_iter it = pr_begin(re, s, n);
    pr_span m[64];
    int k, i, o = 0;
    while ((k = pr_next(&it, m, 64)) > 0 && o < 60000) {
        for (i = 0; i < k && i < 64; i++) o += sprintf(out + o, "%ld,%ld ", (long)m[i].start, (long)m[i].end);
        o += sprintf(out + o, ";");
    }
    out[o] = 0;
    return k;
}
static int pcre(pcre2_code *re, pcre2_match_context *mc, const char *s, size_t n, char *out, int groups) {
    pcre2_match_data *d = pcre2_match_data_create_from_pattern(re, NULL);
    PCRE2_SIZE *v = pcre2_get_ovector_pointer(d), from = 0;
    int o = 0, i, k, empty = 0;
    uint32_t utf;
    pcre2_pattern_info(re, PCRE2_INFO_ALLOPTIONS, &utf);
    for (;;) {
        k = pcre2_match(re, (PCRE2_SPTR)s, n, from, empty ? PCRE2_NOTEMPTY_ATSTART | PCRE2_ANCHORED : 0, d, mc);
        if (k == PCRE2_ERROR_NOMATCH) {
            if (!empty || from >= n) { k = 0; break; }
            from++;
            if (utf & PCRE2_UTF) while (from < n && (s[from] & 0xC0) == 0x80) from++;
            empty = 0;
            continue;
        }
        if (k < 0 || o > 60000) break;
        for (i = 0; i <= groups && i < 64; i++)
            o += i < k && v[2 * i] != PCRE2_UNSET ? sprintf(out + o, "%ld,%ld ", (long)v[2 * i], (long)v[2 * i + 1]) : sprintf(out + o, "-1,-1 ");
        o += sprintf(out + o, ";");
        empty = v[1] <= v[0];
        from = v[1] > v[0] ? v[1] : v[0];
    }
    out[o] = 0;
    pcre2_match_data_free(d);
    return k;
}

static pcre2_match_context *mc;
/* one pattern, on some texts - popt: PCRE2's options, flags: ours */
static void both(const char *p, size_t pn, uint32_t popt, unsigned flags, char **s, size_t *n, int count) {
    static char a[1 << 17], b[1 << 17];
    int err, i;
    PCRE2_SIZE at;
    pr_error e;
    pcre2_code *t = pcre2_compile((PCRE2_SPTR)p, pn, popt | PCRE2_NO_AUTO_POSSESS | PCRE2_NO_START_OPTIMIZE, &err, &at, NULL);
    pr_regex *re = pr_compile(p, pn, flags, &e);
    if (!t || !re) {
        if (!t && !re) return;
        if (t) { refused++; if (verbose || !strstr(e.msg, "support")) { printf("we don't take it (%s): ", e.msg); show("", p, pn); } }
        else { theirs++; if (verbose) { PCRE2_UCHAR m[200]; pcre2_get_error_message(err, m, 200); printf("they don't take it (%s): ", (char *)m); show("", p, pn); } }
        if (t) pcre2_code_free(t);
        pr_free(re);
        return;
    }
    for (i = 0; i < count; i++) {
        int x = ours(re, s[i], n[i], a), y = pcre(t, mc, s[i], n[i], b, pr_group_count(re));
        if (x < 0 || y < 0) { limits++; continue; }
        tried++;
        if (!strcmp(a, b)) { same++; continue; }
        show("DIFFERENT: ", p, pn);
        show("   text  ", s[i], n[i]);
        printf("   ours  %.300s\n   pcre  %.300s\n", a, b);
    }
    pcre2_code_free(t);
    pr_free(re);
}

/* ---- PCRE2's own tests ---- */

static size_t unescape(char *s) {       /* (a subject: \x{..}, \n, \\ ...) */
    char *to = s, *from = s;
    while (*from) {
        if (*from != '\\') { *to++ = *from++; continue; }
        from++;
        switch (*from) {
            case 'n': *to++ = '\n'; from++; break;
            case 't': *to++ = '\t'; from++; break;
            case 'r': *to++ = '\r'; from++; break;
            case 'f': *to++ = '\f'; from++; break;
            case 'a': *to++ = 7; from++; break;
            case 'b': *to++ = 8; from++; break;
            case 'v': *to++ = 11; from++; break;
            case 'e': *to++ = 27; from++; break;
            case 'x':
                if (from[1] == '{') { to += pr_put(to, (uint32_t)strtoul(from + 2, &from, 16)); from++; }
                else { int v = 0, i; from++; for (i = 0; i < 2 && pr_hex(*from) >= 0; i++) v = v * 16 + pr_hex(*from++); *to++ = (char)v; }
                break;
            case '0': case '1': case '2': case '3': { int v = 0, i; for (i = 0; i < 3 && *from >= '0' && *from <= '7'; i++) v = v * 8 + *from++ - '0'; *to++ = (char)v; break; }
            case '=': return (size_t)(to - s);          /* (options, from here on: not for us) */
            case 0: break;
            default: *to++ = *from++;
        }
    }
    return (size_t)(to - s);
}
static void file(const char *path) {
    static char line[1 << 16], pattern[1 << 16], *subjects[400];
    static size_t sizes[400];
    FILE *f = fopen(path, "rb");
    long before = same, tries = tried;
    if (!f) { printf("%s: can't read it\n", path); return; }
    while (fgets(line, sizeof line, f)) {
        size_t n = 0;
        int count = 0, skip = 0, utf = 0;
        uint32_t popt = 0;
        unsigned flags = PR_BYTES;
        char close = line[0], *end, *m;
        if (close == '#' || close == '\n' || close == ' ' || close == '\\') continue;
        strcpy(pattern, line + 1);
        while (1) {     /* (a pattern may go on for more than one line) */
            for (end = pattern + n; *end && *end != close; end++) if (*end == '\\' && end[1]) end++;
            if (*end == close) break;
            n = strlen(pattern);
            if (!fgets(pattern + n, (int)(sizeof pattern - n), f)) break;
        }
        *end = 0;
        for (m = strtok(end + 1, ",\n "); m; m = strtok(NULL, ",\n ")) {
            if (!strcmp(m, "utf")) utf = 1;
            else if (!strcmp(m, "ucp")) popt |= PCRE2_UCP, flags |= PR_UCP;
            else if (!strcmp(m, "dotall")) popt |= PCRE2_DOTALL, flags |= PR_DOTALL;
            else if (!strcmp(m, "multiline")) popt |= PCRE2_MULTILINE, flags |= PR_MULTILINE;
            else if (!strcmp(m, "caseless")) popt |= PCRE2_CASELESS, flags |= PR_CASELESS;
            else if (!strcmp(m, "extended")) popt |= PCRE2_EXTENDED, flags |= PR_EXTENDED;
            else if (!strcmp(m, "ungreedy")) popt |= PCRE2_UNGREEDY, flags |= PR_UNGREEDY;
            else if (!strcmp(m, "anchored")) popt |= PCRE2_ANCHORED, flags |= PR_ANCHORED;
            else if (!strcmp(m, "dupnames")) popt |= PCRE2_DUPNAMES, flags |= PR_DUPNAMES;
            else if (!strcmp(m, "dollar_endonly")) popt |= PCRE2_DOLLAR_ENDONLY, flags |= PR_DOLLAR_END;
            else if (!strcmp(m, "no_auto_capture")) popt |= PCRE2_NO_AUTO_CAPTURE, flags |= PR_NO_CAPTURE;
            else if (!strcmp(m, "aftertext") || !strcmp(m, "allaftertext") || !strcmp(m, "mark") || !strcmp(m, "g") || !strcmp(m, "global") ||
                     !strcmp(m, "no_start_optimize") || !strcmp(m, "startchar") || !strcmp(m, "info") || !strcmp(m, "auto_callout") || !strcmp(m, "bincode")) ;
            else if (strspn(m, "imsxngBI") == strlen(m)) for (; *m; m++) switch (*m) {
                case 'i': popt |= PCRE2_CASELESS; flags |= PR_CASELESS; break;
                case 'm': popt |= PCRE2_MULTILINE; flags |= PR_MULTILINE; break;
                case 's': popt |= PCRE2_DOTALL; flags |= PR_DOTALL; break;
                case 'x': if (popt & PCRE2_EXTENDED) skip = 1; popt |= PCRE2_EXTENDED; flags |= PR_EXTENDED; break;
                case 'n': popt |= PCRE2_NO_AUTO_CAPTURE; flags |= PR_NO_CAPTURE; break;
            } else skip = 1;
        }
        if (utf) popt |= PCRE2_UTF, flags &= ~(unsigned)PR_BYTES;
        while (fgets(line, sizeof line, f) && line[0] != '\n') {
            char *p = line;
            while (*p == ' ') p++;
            p[strcspn(p, "\n")] = 0;
            if (*p == '\\' && p[1] == '=') continue;
            if (count == 400) continue;
            subjects[count] = (char *)malloc(strlen(p) + 8);
            strcpy(subjects[count], p);
            sizes[count] = unescape(subjects[count]);
            count++;
        }
        if (!skip) both(pattern, (size_t)(end - pattern), popt, flags, subjects, sizes, count);
        while (count--) free(subjects[count]);
    }
    fclose(f);
    printf("%s: %ld of %ld the same\n", path, same - before, tried - tries);
}

/* ---- random ones ---- */

static uint32_t state;
static int R(int n) { state ^= state << 13; state ^= state >> 17; state ^= state << 5; return (int)(state % (uint32_t)n); }
static int utf8, groups;
static void put(char *o, const char *s) { strcat(o, s); }
static void either(char *o, int depth);
static void atom(char *o, int depth) {
    static const char *chars[] = {"a","a","b","b","c","1"," ","x"}, *wide[] = {"é","É","ß","k","K","ſ","Σ","ς","日","\\x{1F600}","😀","s"},
        *sets[] = {".","\\d","\\w","\\s","\\W","\\D","\\S","[ab]","[^a]","[a-c1]","[^\\w]","[[:alpha:]]","\\x61","[\\d-]","\\R","\\N","[^\\n]","\\h","[[:^digit:]]"},
        *props[] = {"\\p{L}","\\P{L}","\\p{Lu}","[\\p{Ll}1]","\\p{Greek}","[^\\p{L}]","[é-ü]","[^é]","\\p{Han}","[α-ω]","\\p{N}"},
        *edges[] = {"\\b","\\B","^","$","\\A","\\z","\\Z","\\G"},
        *opens[] = {"(","(","(","(","(?:","(?:","(?=","(?!","(?>","(?i:","(?s:","(?m:","(?-i:","(?|"};
    int k = R(100);
    if (k < 45) { put(o, utf8 && R(3) == 0 ? wide[R(12)] : chars[R(8)]); return; }
    if (k < 62) { put(o, utf8 && R(3) == 0 ? props[R(11)] : sets[R(19)]); return; }
    if (k < 68) { put(o, edges[R(8)]); return; }
    if (k < 71 && groups) { char t[20]; sprintf(t, R(2) ? "\\%d" : "\\g{%d}", 1 + R(groups)); put(o, t); return; }
    if (k < 73) { static const char *behind[] = {"(?<=a)","(?<!a)","(?<=\\w)","(?<=ab|c)","(?<!b\\d)","(?<=^|b)"}; put(o, behind[R(6)]); return; }
    if (k < 74 && groups) { char t[40]; sprintf(t, "(?(%d)a|b)", 1 + R(groups)); put(o, t); return; }
    if (depth <= 0) { put(o, "a"); return; }
    k = R(14);
    put(o, opens[k]);
    if (k < 4) groups++;
    either(o, depth - 1);
    put(o, ")");
}
static void either(char *o, int depth) {
    static const char *times[] = {"*","+","?","{2}","{1,2}","{0,3}","{1,}","{0}"}, *how[] = {"","","","?","+"};
    int n = R(5) < 3 ? 1 : 1 + R(3), i, j;
    for (i = 0; i < n; i++) {
        if (i) put(o, "|");
        for (j = 1 + R(3); j > 0; j--) {
            size_t at = strlen(o);
            atom(o, depth);
            /* (what's zero-width, repeated: PCRE2 has rules of its own) */
            if (o[at] == '^' || o[at] == '$' || (o[at] == '\\' && strchr("bBAzZG", o[at + 1])) || (o[at] == '(' && o[at + 1] == '?' && strchr("=!<", o[at + 2]))) continue;
            /* ((^a|b){0}c: PCRE2 thinks that's anchored) */
            if (R(3) == 0) { put(o, times[R(20) || o[at] == '(' ? R(7) : 7]); put(o, how[R(5)]); }
        }
    }
}
static void random_ones(long count) {
    static const char *bits[] = {"a","a","a","b","b","b","c","A","B","1"," ","\n","x","\r\n"}, *wide[] = {"é","É","ß","ſ","K","Σ","ς","σ","日","😀","k","S"};
    while (count-- > 0) {
        char p[4000] = "", text[4][200], *s[4];
        size_t n[4];
        int i, j;
        groups = 0;
        if (R(6) == 0) put(p, "(?i)");
        either(p, 3);
        for (i = 0; i < 4; i++) {
            text[i][0] = 0;
            for (j = R(14); j > 0; j--) put(text[i], utf8 && R(3) == 0 ? wide[R(12)] : bits[R(14)]);
            s[i] = text[i];
            n[i] = strlen(text[i]);
        }
        both(p, strlen(p), utf8 ? PCRE2_UTF : 0, utf8 ? 0 : PR_BYTES, s, n, 4);
    }
}

int main(int argc, char **argv) {
    int i;
    mc = pcre2_match_context_create(NULL);
    pcre2_set_match_limit(mc, 2000000);
    for (i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "-v")) { verbose = 1; continue; }
        if (!strcmp(argv[i], "-r") || !strcmp(argv[i], "-u")) {
            long count = i + 1 < argc ? atol(argv[i + 1]) : 100000;
            utf8 = argv[i][1] == 'u';
            state = i + 2 < argc ? (uint32_t)atol(argv[i + 2]) * 2654435761u + 1 : 1;
            random_ones(count);
            break;
        }
        file(argv[i]);
    }
    printf("%ld tried, %ld the same, %ld different (patterns only they take: %ld, only we take: %ld; limits: %ld)\n", tried, same, tried - same, refused, theirs, limits);
    return tried != same;
}
