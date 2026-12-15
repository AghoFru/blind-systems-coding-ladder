#include "request.h"

#include <ctype.h>
#include <stdlib.h>
#include <string.h>

#define MAX_CONTENT_LENGTH_DIGITS 9

void reader_init(Reader *r, const char *data, size_t len) {
    r->data = data;
    r->len = len;
    r->pos = 0;
}

int reader_next_line(Reader *r, Buf *line) {
    if (r->pos >= r->len) {
        return 0;
    }
    size_t end = r->pos;
    while (end < r->len && r->data[end] != '\n') {
        end++;
    }
    buf_clear(line);
    buf_append(line, r->data + r->pos, end - r->pos);
    r->pos = end < r->len ? end + 1 : end;
    if (line->len > 0 && line->data[line->len - 1] == '\r') {
        line->data[--line->len] = '\0';
    }
    return 1;
}

static void reader_skip(Reader *r, size_t n) {
    size_t left = r->len - r->pos;
    r->pos += n < left ? n : left;
}

static int is_upper_word(const char *s) {
    if (*s == '\0') {
        return 0;
    }
    for (; *s != '\0'; s++) {
        if (*s < 'A' || *s > 'Z') {
            return 0;
        }
    }
    return 1;
}

static int is_header_name(const char *s, size_t n) {
    if (n == 0) {
        return 0;
    }
    for (size_t i = 0; i < n; i++) {
        unsigned char c = (unsigned char)s[i];
        if (!(isalnum(c) || c == '-') || c > 127) {
            return 0;
        }
    }
    return 1;
}

static int is_content_length(const char *s, size_t n) {
    static const char name[] = "content-length";
    if (n != sizeof(name) - 1) {
        return 0;
    }
    for (size_t i = 0; i < n; i++) {
        if (tolower((unsigned char)s[i]) != name[i]) {
            return 0;
        }
    }
    return 1;
}

/* Parses a Content-Length value. Returns 0 when it is invalid. */
static int parse_length(const char *s, size_t n, size_t *out) {
    size_t start = 0;
    while (start < n && (s[start] == ' ' || s[start] == '\t')) {
        start++;
    }
    while (n > start && (s[n - 1] == ' ' || s[n - 1] == '\t')) {
        n--;
    }
    if (n == start || n - start > MAX_CONTENT_LENGTH_DIGITS) {
        return 0;
    }
    size_t value = 0;
    for (size_t i = start; i < n; i++) {
        if (s[i] < '0' || s[i] > '9') {
            return 0;
        }
        value = value * 10 + (size_t)(s[i] - '0');
    }
    *out = value;
    return 1;
}

static void check_request_line(const char *line, Request *req) {
    const char *parts[3];
    size_t lens[3];
    size_t count = 0;
    const char *start = line;
    int bad = 0;
    for (;;) {
        const char *sp = strchr(start, ' ');
        size_t n = sp != NULL ? (size_t)(sp - start) : strlen(start);
        if (count < 3) {
            parts[count] = start;
            lens[count] = n;
        }
        if (n == 0) {
            bad = 1;
        }
        count++;
        if (sp == NULL) {
            break;
        }
        start = sp + 1;
    }
    if (count != 3 || bad) {
        req->reason = "bad request line";
        return;
    }
    char *method = xdup(parts[0], lens[0]);
    if (!is_upper_word(method)) {
        req->reason = "bad method";
    } else if (lens[2] != 8 || memcmp(parts[2], "HTTP/1.1", 8) != 0) {
        req->reason = "bad version";
    } else if (parts[1][0] != '/') {
        req->reason = "bad target";
    } else {
        size_t plen = 0;
        while (plen < lens[1] && parts[1][plen] != '?') {
            plen++;
        }
        req->method = method;
        req->path = xdup(parts[1], plen);
        return;
    }
    free(method);
}

/* Returns the first header failure (or NULL) and sets the body length to skip. */
static const char *check_headers(const StrVec *block, size_t *body_len) {
    const char *reason = NULL;
    int seen = 0;
    *body_len = 0;
    for (size_t i = 1; i < block->len; i++) {
        const char *h = block->items[i];
        const char *colon = strchr(h, ':');
        if (colon == NULL || !is_header_name(h, (size_t)(colon - h))) {
            if (reason == NULL) {
                reason = "bad header";
            }
            continue;
        }
        if (!is_content_length(h, (size_t)(colon - h))) {
            continue;
        }
        size_t value = 0;
        const char *text = colon + 1;
        int ok = parse_length(text, strlen(text), &value);
        if (seen == 0 && ok) {
            *body_len = value;
        }
        seen++;
        if (!ok && reason == NULL) {
            reason = "bad content-length";
        }
    }
    if (seen > 1 && reason == NULL) {
        reason = "bad content-length";
    }
    return reason;
}

int reader_next_request(Reader *r, Request *req) {
    StrVec block;
    Buf line;
    sv_init(&block);
    buf_init(&line);
    while (reader_next_line(r, &line)) {
        if (line.len == 0) {
            if (block.len == 0) {
                continue;
            }
            break;
        }
        sv_push(&block, line.data, line.len);
    }
    buf_free(&line);
    if (block.len == 0) {
        sv_free(&block);
        return 0;
    }
    req->method = NULL;
    req->path = NULL;
    req->reason = NULL;
    check_request_line(block.items[0], req);
    size_t body_len = 0;
    const char *header_reason = check_headers(&block, &body_len);
    if (req->reason == NULL) {
        req->reason = header_reason;
    }
    reader_skip(r, body_len);
    sv_free(&block);
    return 1;
}

void request_free(Request *req) {
    free(req->method);
    free(req->path);
    req->method = NULL;
    req->path = NULL;
}
