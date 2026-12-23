#include "cyaml.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CYAML_MAX_DEPTH 64
#define CYAML_INIT_KEYS 64

typedef struct {
    int indent;
    int key_count;
    int key_cap;
    char **keys;
} cyaml_frame;

static void set_err(cyaml_diag *d, int line, int col, const char *msg) {
    d->ok = 0;
    d->line = line;
    d->col = col;
    snprintf(d->message, sizeof(d->message), "%s", msg);
}

static void free_frames(cyaml_frame *frames, int depth) {
    for (int i = 0; i <= depth && i < CYAML_MAX_DEPTH; i++) {
        for (int k = 0; k < frames[i].key_count; k++) {
            free(frames[i].keys[k]);
        }
        free(frames[i].keys);
        frames[i].keys = NULL;
        frames[i].key_count = 0;
        frames[i].key_cap = 0;
    }
}

static int frame_has_key(const cyaml_frame *f, const char *key, size_t klen) {
    for (int i = 0; i < f->key_count; i++) {
        if (strlen(f->keys[i]) == klen && strncmp(f->keys[i], key, klen) == 0) {
            return 1;
        }
    }
    return 0;
}

static int frame_add_key(cyaml_frame *f, const char *key, size_t klen) {
    if (f->key_count >= f->key_cap) {
        int next_cap = f->key_cap ? f->key_cap * 2 : CYAML_INIT_KEYS;
        char **next = (char **)realloc(f->keys, (size_t)next_cap * sizeof(char *));
        if (!next) return 0;
        f->keys = next;
        f->key_cap = next_cap;
    }
    char *copy = (char *)malloc(klen + 1);
    if (!copy) return 0;
    memcpy(copy, key, klen);
    copy[klen] = '\0';
    f->keys[f->key_count++] = copy;
    return 1;
}

cyaml_diag cyaml_lint_buf(const char *buf, size_t len, cyaml_opts opts) {
    cyaml_diag diag;
    memset(&diag, 0, sizeof(diag));
    diag.ok = 1;

    if (!buf && len > 0) {
        set_err(&diag, 1, 1, "null buffer");
        return diag;
    }

    cyaml_frame frames[CYAML_MAX_DEPTH];
    memset(frames, 0, sizeof(frames));
    int depth = 0;
    frames[0].indent = 0;

    int line_no = 1;
    size_t i = 0;

    while (i < len) {
        size_t line_start = i;
        while (i < len && buf[i] != '\n') i++;
        size_t line_end = i;
        if (i < len && buf[i] == '\n') i++;

        size_t trim_end = line_end;
        if (trim_end > line_start && buf[trim_end - 1] == '\r') trim_end--;

        size_t p = line_start;
        int indent = 0;
        while (p < trim_end && (buf[p] == ' ' || buf[p] == '\t')) {
            if (buf[p] == '\t') {
                set_err(&diag, line_no, (int)(p - line_start + 1), "tab character in indentation");
                free_frames(frames, depth);
                return diag;
            }
            indent++;
            p++;
        }

        if (p == trim_end || buf[p] == '#') {
            line_no++;
            continue;
        }

        if (opts.check_trailing_ws && trim_end > p &&
            (buf[trim_end - 1] == ' ' || buf[trim_end - 1] == '\t')) {
            set_err(&diag, line_no, (int)(trim_end - line_start), "trailing whitespace");
            free_frames(frames, depth);
            return diag;
        }

        while (depth > 0 && indent < frames[depth].indent) {
            for (int k = 0; k < frames[depth].key_count; k++) {
                free(frames[depth].keys[k]);
                frames[depth].keys[k] = NULL;
            }
            frames[depth].key_count = 0;
            depth--;
        }

        if (indent > frames[depth].indent) {
            if (depth + 1 >= CYAML_MAX_DEPTH) {
                set_err(&diag, line_no, indent + 1, "max nesting depth exceeded");
                free_frames(frames, depth);
                return diag;
            }
            depth++;
            frames[depth].indent = indent;
            frames[depth].key_count = 0;
        } else if (indent != frames[depth].indent) {
            set_err(&diag, line_no, indent + 1, "mismatched indentation");
            free_frames(frames, depth);
            return diag;
        }

        char quote = 0;
        int escaped = 0;
        for (size_t q = p; q < trim_end; q++) {
            char c = buf[q];
            if (quote == 0) {
                if (c == '#') break;
                if (c == '"' || c == '\'') {
                    quote = c;
                    escaped = 0;
                }
            } else if (quote == '"') {
                if (escaped) {
                    escaped = 0;
                } else if (c == '\\') {
                    escaped = 1;
                } else if (c == '"') {
                    quote = 0;
                }
            } else if (quote == '\'') {
                if (c == '\'') {
                    if (q + 1 < trim_end && buf[q + 1] == '\'') {
                        q++;
                    } else {
                        quote = 0;
                    }
                }
            }
        }
        if (quote != 0) {
            set_err(&diag, line_no, (int)(trim_end - line_start + 1), "unterminated quote");
            free_frames(frames, depth);
            return diag;
        }

        if (opts.check_duplicates && buf[p] != '-') {
            size_t kstart = p;
            size_t kend = p;
            while (kend < trim_end && buf[kend] != ':' && buf[kend] != '\n') kend++;
            if (kend < trim_end && buf[kend] == ':') {
                size_t klen = kend - kstart;
                while (klen > 0 && (buf[kstart + klen - 1] == ' ' || buf[kstart + klen - 1] == '\t')) {
                    klen--;
                }
                if (klen > 0) {
                    if (frame_has_key(&frames[depth], buf + kstart, klen)) {
                        set_err(&diag, line_no, (int)(kstart - line_start + 1), "duplicate key");
                        free_frames(frames, depth);
                        return diag;
                    }
                    if (!frame_add_key(&frames[depth], buf + kstart, klen)) {
                        set_err(&diag, line_no, 1, "out of memory");
                        free_frames(frames, depth);
                        return diag;
                    }
                }
            }
        }

        line_no++;
    }

    free_frames(frames, depth);
    return diag;
}
