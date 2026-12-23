#include "cyaml.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

int main(void) {
    cyaml_opts opts = {
        .check_duplicates = 1,
        .check_trailing_ws = 0,
        .allow_multiline_quotes = 1
    };

    const char ok_yaml[] =
        "a: \"line1\n"
        "line2\"\n"
        "b: 'part1''part2\n"
        "part3'\n";
    cyaml_diag d_ok = cyaml_lint_buf(ok_yaml, sizeof(ok_yaml) - 1, opts);
    assert(d_ok.ok == 1);

    const char dup_yaml[] =
        "a: \"l1\n"
        "l2\"\n"
        "b: 1\n"
        "a: 2\n";
    cyaml_diag d_dup = cyaml_lint_buf(dup_yaml, sizeof(dup_yaml) - 1, opts);
    assert(d_dup.ok == 0);
    assert(d_dup.line == 4);
    assert(strcmp(d_dup.message, "duplicate key") == 0);

        /* CRLF + escaped quote/backslash inside multiline value, then duplicate key */
    {
        const char *doc =
            "k: \"line1\r\n"
            "k: still_inside\r\n"
            "escaped \\\" quote\r\n"
            "trailing \\\\\r\n"
            "\"\r\n"
            "k: \"dup\"\r\n";
        cyaml_opts opts;
        memset(&opts, 0, sizeof(opts));
        opts.allow_multiline_quotes = 1;
        opts.check_duplicates = 1;

        cyaml_diag diag = cyaml_lint_buf(doc, strlen(doc), opts);
        if (diag.ok || diag.line != 6) {
            fprintf(stderr, "expected dup on line 6, got ok=%d line=%d col=%d\n",
                    diag.ok, diag.line, diag.col);
            return 1;
        }
    }

    return 0;
}
