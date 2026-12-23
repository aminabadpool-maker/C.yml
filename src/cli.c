#include "cyaml.h"

#include <stdio.h>
#include <stdlib.h>

static char *read_stream(FILE *fp, size_t *out_len) {
    size_t cap = 4096, len = 0;
    char *buf = (char *)malloc(cap);
    if (!buf) return NULL;
    for (;;) {
        if (len + 1024 >= cap) {
            cap *= 2;
            char *nb = (char *)realloc(buf, cap);
            if (!nb) {
                free(buf);
                return NULL;
            }
            buf = nb;
        }
        size_t n = fread(buf + len, 1, cap - len - 1, fp);
        len += n;
        if (n == 0) break;
    }
    buf[len] = '\0';
    *out_len = len;
    return buf;
}

int main(int argc, char **argv) {
    cyaml_opts opts = { .check_duplicates = 1, .check_trailing_ws = 0 };
    const char *path = NULL;

    for (int i = 1; i < argc; i++) {
        if (argv[i][0] == '-' && argv[i][1] == '-' && argv[i][2] == 's' &&
            argv[i][3] == 't' && argv[i][4] == 'r' && argv[i][5] == 'i' &&
            argv[i][6] == 'c' && argv[i][7] == 't' && argv[i][8] == '\0') {
            opts.check_trailing_ws = 1;
        } else {
            path = argv[i];
        }
    }

    FILE *fp = stdin;
    if (path && !(path[0] == '-' && path[1] == '\0')) {
        fp = fopen(path, "rb");
        if (!fp) {
            perror(path);
            return 2;
        }
    }

    size_t len = 0;
    char *buf = read_stream(fp, &len);
    if (fp != stdin) fclose(fp);
    if (!buf) {
        fprintf(stderr, "out of memory\n");
        return 2;
    }

    cyaml_diag d = cyaml_lint_buf(buf, len, opts);
    free(buf);

    if (!d.ok) {
        fprintf(stderr, "%s:%d:%d: error: %s\n",
                path ? path : "<stdin>", d.line, d.col, d.message);
        return 1;
    }
    return 0;
}
