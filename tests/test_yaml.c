#include "cyaml.h"

#include <assert.h>
#include <string.h>

int main(void) {
    cyaml_opts opts = { .check_duplicates = 1, .check_trailing_ws = 1 };

    const char *ok_yml =
        "name: ci\n"
        "jobs:\n"
        "  build:\n"
        "    runs-on: ubuntu-latest\n";
    cyaml_diag d = cyaml_lint_buf(ok_yml, strlen(ok_yml), opts);
    assert(d.ok == 1);

    const char *tab_yml = "name: ci\n\truns-on: ubuntu-latest\n";
    d = cyaml_lint_buf(tab_yml, strlen(tab_yml), opts);
    assert(d.ok == 0 && d.line == 2);

    const char *dup_yml = "a: 1\na: 2\n";
    d = cyaml_lint_buf(dup_yml, strlen(dup_yml), opts);
    assert(d.ok == 0 && d.line == 2);

    const char *quote_yml = "msg: \"hello\n";
    d = cyaml_lint_buf(quote_yml, strlen(quote_yml), opts);
    assert(d.ok == 0 && d.line == 1);

    return 0;
}
