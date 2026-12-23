#include "cyaml.h"

#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>

#define CYAML_MAX_DEPTH 64
#define CYAML_INIT_KEYS 64
#define CYAML_INIT_BUCKETS 128

typedef struct {
    int indent;
    int key_count;
    int key_cap;
    char **keys;
    int bucket_cap;
    int *buckets; /* index into keys[], -1 = empty */
} cyaml_frame;

static uint64_t cyaml_hash_bytes(const char *s, size_t len) {
    uint64_t h = 14695981039346656037ULL;
    for (size_t i = 0; i < len; i++) {
        h ^= (unsigned char)s[i];
        h *= 1099511628211ULL;
    }
    return h;
}

static int frame_rehash(cyaml_frame *f, int new_bucket_cap) {
    int *nb = (int *)malloc((size_t)new_bucket_cap * sizeof(int));
    if (!nb) return 0;
    for (int i = 0; i < new_bucket_cap; i++) nb[i] = -1;
    uint64_t mask = (uint64_t)(new_bucket_cap - 1);
    for (int i = 0; i < f->key_count; i++) {
        size_t klen = strlen(f->keys[i]);
        uint64_t slot = cyaml_hash_bytes(f->keys[i], klen) & mask;
        while (nb[slot] != -1) {
            slot = (slot + 1) & mask;
        }
        nb[slot] = i;
    }
    free(f->buckets);
    f->buckets = nb;
    f->bucket_cap = new_bucket_cap;
    return 1;
}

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
        free(frames[i].buckets);
        frames[i].keys = NULL;
        frames[i].buckets = NULL;
        frames[i].key_count = 0;
        frames[i].key_cap = 0;
        frames[i].bucket_cap = 0;
    }
}

static int frame_has_key(const cyaml_frame *f, const char *key, size_t klen) {
    if (!f->buckets || f->bucket_cap <= 0 || f->key_count == 0) return 0;
    uint64_t mask = (uint64_t)(f->bucket_cap - 1);
    uint64_t slot = cyaml_hash_bytes(key, klen) & mask;
    for (;;) {
        int idx = f->buckets[slot];
        if (idx == -1) return 0;
        if (idx < 0 || idx >= f->key_count) return 0;
        const char *existing = f->keys[idx];
        if (!existing) { slot = (slot + 1) & mask; continue; }
        if (strlen(existing) == klen && memcmp(existing, key, klen) == 0) {
            return 1;
        }
        slot = (slot + 1) & mask;
    }
}

static int frame_add_key(cyaml_frame *f, const char *key, size_t klen) {
    if (f->key_count >= f->key_cap) {
        int next_cap = f->key_cap ? f->key_cap * 2 : CYAML_INIT_KEYS;
        char **next = (char **)realloc(f->keys, (size_t)next_cap * sizeof(char *));
        if (!next) return 0;
        f->keys = next;
        f->key_cap = next_cap;
    }
    int need_buckets = (f->key_count + 1) * 10 >= f->bucket_cap * 7;
    if (!f->buckets || need_buckets) {
        int next_bcap = f->bucket_cap ? f->bucket_cap * 2 : CYAML_INIT_BUCKETS;
        while ((f->key_count + 1) * 10 >= next_bcap * 7) next_bcap *= 2;
        if (!frame_rehash(f, next_bcap)) return 0;
    }
    char *copy = (char *)malloc(klen + 1);
    if (!copy) return 0;
    memcpy(copy, key, klen);
    copy[klen] = '\0';
    int idx = f->key_count;
    f->keys[idx] = copy;
    f->key_count++;

    uint64_t mask = (uint64_t)(f->bucket_cap - 1);
    uint64_t slot = cyaml_hash_bytes(key, klen) & mask;
    while (f->buckets[slot] != -1) {
        slot = (slot + 1) & mask;
    }
    f->buckets[slot] = idx;
    return 1;
}



static int cyaml_scan_quoted_span(const char *buf, size_t len, size_t *pos,
                                  char quote, int *line_no) {
    size_t start = *pos;
    size_t kpos = start;
    while (kpos < len) {
        const char *hit = (const char *)memchr(buf + kpos, quote, len - kpos);
        if (!hit) {
            const char *q = buf + kpos;
            const char *end = buf + len;
            while (q < end) {
                const char *nl = (const char *)memchr(q, '\n', (size_t)(end - q));
                if (!nl) break;
                (*line_no)++;
                q = nl + 1;
            }
            *pos = len;
            return 0;
        }

        size_t hit_idx = (size_t)(hit - buf);
        const char *q = buf + kpos;
        const char *end = buf + hit_idx;
        while (q < end) {
            const char *nl = (const char *)memchr(q, '\n', (size_t)(end - q));
            if (!nl) break;
            (*line_no)++;
            q = nl + 1;
        }

        if (quote == '"') {
            size_t bs = 0;
            size_t k = hit_idx;
            while (k > start && buf[k - 1] == '\\') {
                bs++;
                k--;
            }
            kpos = hit_idx + 1;
            if ((bs & 1u) == 0) {
                *pos = kpos;
                return 1;
            }
        } else {
            if (hit_idx + 1 < len && buf[hit_idx + 1] == '\'') {
                kpos = hit_idx + 2;
                continue;
            }
            *pos = hit_idx + 1;
            return 1;
        }
    }
    *pos = len;
    return 0;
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

        const char *nul_pos = (const char *)memchr(buf + line_start, '\0', trim_end - line_start);
        if (nul_pos) {
            set_err(&diag, line_no, (int)((size_t)(nul_pos - (buf + line_start)) + 1), "embedded NUL byte");
            free_frames(frames, depth);
            return diag;
        }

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
            free(frames[depth].buckets);
            frames[depth].buckets = NULL;
            frames[depth].bucket_cap = 0;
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
            if (quote == '"' && !escaped) {
                const char *hit_q = (const char *)memchr(buf + q, '"', trim_end - q);
                const char *hit_b = (const char *)memchr(buf + q, '\\', trim_end - q);
                const char *nxt = hit_q;
                if (hit_b && (!nxt || hit_b < nxt)) nxt = hit_b;
                if (!nxt) {
                    q = trim_end;
                    break;
                }
                q = (size_t)(nxt - buf);
            } else if (quote == '\'') {
                const char *hit_s = (const char *)memchr(buf + q, '\'', trim_end - q);
                if (!hit_s) {
                    q = trim_end;
                    break;
                }
                q = (size_t)(hit_s - buf);
            }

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
                if (q + 1 < trim_end && buf[q + 1] == '\'') {
                    q++;
                } else {
                    quote = 0;
                }
            }
        }
        if (opts.allow_multiline_quotes && quote != 0 && i < len) {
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
            size_t qpos = i;
            int qline = line_no + 1;
            if (cyaml_scan_quoted_span(buf, len, &qpos, quote, &qline)) {
                size_t next_nl = qpos;
                while (next_nl < len && buf[next_nl] != '\n') next_nl++;
                if (next_nl < len && buf[next_nl] == '\n') {
                    next_nl++;
                    qline++;
                }
                quote = 0;
                line_no = qline;
                i = next_nl;
                continue;
            }
            line_no = qline;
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
