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

static char *build_large_yaml(size_t sections, size_t *out_len) {
    size_t cap = sections * 128 + 4096;
    char *buf = (char *)malloc(cap);
    if (!buf) return NULL;

    size_t len = 0;
    len += (size_t)snprintf(buf + len, cap - len, "name: stress-ci\njobs:\n");

    for (size_t s = 0; s < sections; s++) {
        if (len + 512 >= cap) {
            cap *= 2;
            char *nb = (char *)realloc(buf, cap);
            if (!nb) {
                free(buf);
                return NULL;
            }
            buf = nb;
        }
        len += (size_t)snprintf(
            buf + len, cap - len,
            "  job_%zu:\n"
            "    runs-on: ubuntu-latest\n"
            "    env:\n"
            "      KEY_A: \"val_%zu\"\n"
            "      KEY_B: 'it''s ok'\n"
            "      KEY_C: \"esc \\\"quote\\\" here\"\n"
            "    steps:\n"
            "      - name: step_%zu\n"
            "        run: echo ok\r\n",
            s, s, s
        );
    }

    *out_len = len;
    return buf;
}

int main(void) {
    cyaml_opts strict_opts = { .check_duplicates = 1, .check_trailing_ws = 1 };

    /* 1. Large valid YAML stress + throughput */
    size_t len = 0;
    char *doc = build_large_yaml(4000, &len);
    assert(doc != NULL);

    double t0 = now_ms();
    cyaml_diag d = cyaml_lint_buf(doc, len, strict_opts);
    double t1 = now_ms();
    assert(d.ok == 1);
    printf("[STRESS] large valid YAML (%zu bytes): %.2f ms\n", len, t1 - t0);
    free(doc);

    /* 2. Duplicate key inside nested block */
    const char *dup_nested =
        "jobs:\n"
        "  build:\n"
        "    runs-on: ubuntu-latest\n"
        "    runs-on: macos-latest\n";
    d = cyaml_lint_buf(dup_nested, strlen(dup_nested), strict_opts);
    assert(d.ok == 0 && d.line == 4);

    /* 3. Escaped quote vs unterminated quote */
    const char *esc_ok = "msg: \"a \\\"b\\\" c\"\n";
    d = cyaml_lint_buf(esc_ok, strlen(esc_ok), strict_opts);
    assert(d.ok == 1);

    const char *esc_bad = "msg: \"a \\\"\n";
    d = cyaml_lint_buf(esc_bad, strlen(esc_bad), strict_opts);
    assert(d.ok == 0 && d.line == 1);

    /* 4. Trailing whitespace under strict mode */
    const char *trail_bad = "name: ci   \n";
    d = cyaml_lint_buf(trail_bad, strlen(trail_bad), strict_opts);
    assert(d.ok == 0 && d.line == 1);

    /* 5. Comments and blank lines between indent levels */
    const char *comments_ok =
        "a: 1\n"
        "\n"
        "  # comment\n"
        "b: 2\n";
    d = cyaml_lint_buf(comments_ok, strlen(comments_ok), strict_opts);
    assert(d.ok == 1);

    /* 6. Deep nesting limit check */
    size_t cap = 8192;
    char *deep = (char *)malloc(cap);
    assert(deep != NULL);
    size_t dlen = 0;
    for (int depth = 0; depth < 70; depth++) {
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

    printf("[OK] test_stress passed.\n");
    return 0;
}
