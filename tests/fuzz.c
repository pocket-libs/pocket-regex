/* Anything goes: random bytes, pieces of patterns & mangled ones, on random texts - compiled with
 * the sanitizers. No crash, no hang; & whatever matches is somewhere in the text
 *
 *     fuzz [rounds] [seed]
 */
#define PR_IMPLEMENTATION
#define PR_STEP_LIMIT 20000
#include "../pocketregex.h"
#include <stdio.h>
#include <stdlib.h>

static uint32_t state = 1;
static uint32_t R(uint32_t n) { state ^= state << 13; state ^= state >> 17; state ^= state << 5; return state % n; }

int main(int argc, char **argv) {
    static const char *bits[] = {"(","(",")",")","[","]","[^","{","}","{2}","{1,3}","{0}","{3,}","*","+","?","*?","++","|","^","$",".","\\","\\1","\\2","\\g{-1}","\\k<a>",
        "(?<a>","(?'b'","(?:","(?=","(?!","(?<=","(?<!","(?>","(?|","(?R)","(?1)","(?-1)","(?+1)","(?&a)","(?P=a)","(?P>a)","(?(1)","(?(<a>)","(?(R)","(?(DEFINE)","(?(?=",
        "(?i)","(?x)","(?s-m:","(?J)","(?^","(?#","\\Q","\\E","\\p{L}","\\p{Greek}","\\P{^Lu}","\\pN","\\d","\\W","\\s","\\h","\\R","\\b","\\B","\\A","\\z","\\Z","\\G","\\K","\\N",
        "\\x41","\\x{1F600}","\\012","\\cA","\\o{12}","[[:alpha:]]","[:^digit:]","-","a","a","a","b","b","c","A","é","É","ß","😀","\xFF","\xC3"," ","\n","1","#",",","(*FAIL)","(*COMMIT)","(*SKIP)","(*PRUNE)"};
    long rounds = argc > 1 ? atol(argv[1]) : 200000, good = 0, found = 0, limits = 0;
    if (argc > 2) state = (uint32_t)atol(argv[2]) * 2654435761u + 1;
    while (rounds-- > 0) {
        char p[600], text[100], *exact;
        size_t n = 0, t = 0;
        int k, count = 1 + (int)R(16);
        unsigned flags = 0;
        pr_regex *re;
        pr_error err;
        for (k = 0; k < count; k++) {
            const char *b = bits[R(sizeof bits / sizeof *bits)];
            if (R(30) == 0) p[n++] = (char)R(256);
            else { memcpy(p + n, b, strlen(b)); n += strlen(b); }
        }
        while (R(3) == 0) p[R((uint32_t)n)] = (char)R(256);
        for (k = (int)R(30); k > 0; k--) {
            const char *b = R(2) ? "a" : bits[80 + R(16)];
            memcpy(text + t, b, strlen(b)); t += strlen(b);
            if (t > 80) break;
        }
        if (R(2)) flags = R(8192);
        /* (each, exactly as long as it is: one byte too many, & we'd know) */
        exact = (char *)malloc(n ? n : 1);
        memcpy(exact, p, n);
        re = pr_compile(exact, n, flags, &err);
        free(exact);
        if (!re) { if (!err.msg || err.offset > n) { printf("an error, with no reason\n"); return 1; } continue; }
        good++;
        exact = (char *)malloc(t ? t : 1);
        memcpy(exact, text, t);
        {
            pr_iter it = pr_begin(re, exact, t);
            pr_span m[12];
            int x, i, turns = 0;
            char *s;
            size_t size;
            while ((x = pr_next(&it, m, 12)) > 0) {
                found++;
                if (++turns > (int)t * 2 + 4) { printf("no end to it: %.*s\n", (int)n, p); return 1; }
                for (i = 0; i < x && i < 12; i++)
                    if (m[i].start < -1 || m[i].end > (ptrdiff_t)t || (m[i].start < 0) != (m[i].end < 0)) { printf("out of the text: %.*s\n", (int)n, p); return 1; }
            }
            if (x < 0) limits++;
            s = pr_replace(re, exact, t, "<$1${a}$0>", (size_t)-1, 0, &size);
            free(s);
        }
        free(exact);
        pr_free(re);
    }
    printf("%ld patterns that make sense, %ld matches, %ld gave up\n", good, found, limits);
    return 0;
}
