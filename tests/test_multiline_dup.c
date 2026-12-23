#include "cyaml.h"
#include <assert.h>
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

    return 0;
}
