#define _POSIX_C_SOURCE 199309L
#include "cyaml.h"

#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

static double now_ms(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (double)ts.tv_sec * 1000.0 + (double)ts.tv_nsec / 1e6;
}

static char *build_mega_yaml(size_t sections, size_t *out_len) {
    size_t cap = sections * 160 + 65536;
    char *buf = (char *)malloc(cap);
    if (!buf) return NULL;

    size_t len = 0;
    len += (size_t)snprintf(buf + len, cap - len, "name: mega-stress\njobs:\n");

    for (size_t s = 0; s < sections; s++) {
        if (len + 1024 >= cap) {
            cap = cap + cap / 2 + 65536;
            char *nb = (char *)realloc(buf, cap);
            if (!nb) {
                free(buf);
                return NULL;
            }
            buf = nb;
        }
        int n = snprintf(
            buf + len, cap - len,
            "  job_%zu:\n"
            "    runs-on: linux-arm64\n"
            "    env:\n"
            "      KEY_A: \"val_%zu\"\n"
            "      KEY_B: 'it''s ok'\n"
            "      KEY_C: \"esc \\\"quote\\\" \\\\ slash %zu\"\n"
            "    steps:\n"
            "      - name: step_%zu\n"
            "        run: echo ok\r\n",
            s, s, s, s
        );
        if (n <= 0 || (size_t)n >= cap - len) {
            free(buf);
            return NULL;
        }
        len += (size_t)n;
    }

    *out_len = len;
    return buf;
}

int main(void) {
    cyaml_opts strict_opts = { .check_duplicates = 1, .check_trailing_ws = 1 };

    /* 1. Mega valid YAML (~8-10 MB depending on sections) */
    size_t len = 0;
    char *doc = build_mega_yaml(50000, &len);
    assert(doc != NULL);

    double t0 = now_ms();
    cyaml_diag d = cyaml_lint_buf(doc, len, strict_opts);
    double t1 = now_ms();
    assert(d.ok == 1);
    printf("[MEGA] valid YAML (%zu bytes, 50000 jobs): %.2f ms\n", len, t1 - t0);
    free(doc);

    /* 2. Embedded NUL byte inside buffer */
    char nul_buf[] = "a: 1\n\0b: 2\n";
    d = cyaml_lint_buf(nul_buf, sizeof(nul_buf) - 1, strict_opts);
    printf("[DIAG] NUL ok=%d line=%d col=%d\n", d.ok, d.line, d.col);
    assert(d.ok == 0);

    /* 3. Duplicate key in sibling-like nested env blocks */
    const char *dup_env =
        "jobs:\n"
        "  build:\n"
        "    env:\n"
        "      FOO: \"1\"\n"
        "      FOO: \"2\"\n";
    d = cyaml_lint_buf(dup_env, strlen(dup_env), strict_opts);
    assert(d.ok == 0);

    /* 4. Long quoted value stress (256 KB) */
    size_t qlen = 262144;
    char *qdoc = (char *)malloc(qlen + 32);
    assert(qdoc != NULL);
    memcpy(qdoc, "blob: \"", 7);
    for (size_t i = 0; i < qlen; i++) {
        qdoc[7 + i] = (i % 97 == 0) ? 'x' : 'a';
    }
    memcpy(qdoc + 7 + qlen, "\"\n", 3);
    t0 = now_ms();
    d = cyaml_lint_buf(qdoc, 7 + qlen + 2, strict_opts);
    t1 = now_ms();
    assert(d.ok == 1);
    printf("[MEGA] quoted blob (%zu bytes): %.2f ms\n", 7 + qlen + 2, t1 - t0);
    free(qdoc);

    /* 5. Deep indentation bomb (200 levels) */
    size_t cap = 131072;
    char *deep = (char *)malloc(cap);
    assert(deep != NULL);
    size_t dlen = 0;
    for (int depth = 0; depth < 200; depth++) {
        size_t need = (size_t)(depth * 2) + 32;
        if (dlen + need >= cap) {
            while (dlen + need >= cap) cap *= 2;
            char *nb = (char *)realloc(deep, cap);
            assert(nb != NULL);
            deep = nb;
        }
        for (int sp = 0; sp < depth * 2; sp++) deep[dlen++] = ' ';
        int n = snprintf(deep + dlen, cap - dlen, "k%d:\n", depth);
        assert(n > 0 && (size_t)n < cap - dlen);
        dlen += (size_t)n;
    }
    d = cyaml_lint_buf(deep, dlen, strict_opts);
    assert(d.ok == 0);
    free(deep);

    printf("[OK] test_mega_stress passed.\n");
    return 0;
}
