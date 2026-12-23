#ifndef CYAML_H
#define CYAML_H

#include <stddef.h>

typedef struct {
    int ok;
    int line;
    int col;
    char message[160];
} cyaml_diag;

typedef struct {
    int check_duplicates;
    int check_trailing_ws;
    int allow_multiline_quotes;
} cyaml_opts;

cyaml_diag cyaml_lint_buf(const char *buf, size_t len, cyaml_opts opts);

#endif
