#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "buf.h"
#include "output.h"
#include "path.h"
#include "request.h"
#include "trie.h"

/* Reads route lines up to the "---" line and prints the duplicate error lines. */
static void load_table(Reader *reader, Trie *trie, Buf *out) {
    Buf line;
    buf_init(&line);
    int line_no = 0;
    while (reader_next_line(reader, &line)) {
        if (strcmp(line.data, "---") == 0) {
            break;
        }
        line_no++;
        if (line.len > 0 && line.data[0] == '#') {
            continue;
        }
        char *fields[4];
        int count = 0;
        char *cursor = line.data;
        while (count < 5) {
            while (*cursor == ' ') {
                *cursor++ = '\0';
            }
            if (*cursor == '\0') {
                break;
            }
            if (count < 4) {
                fields[count] = cursor;
            }
            count++;
            while (*cursor != '\0' && *cursor != ' ') {
                cursor++;
            }
        }
        if (count != 4 || strcmp(fields[0], "route") != 0) {
            continue;
        }
        if (!trie_insert(trie, fields[1], fields[2], fields[3])) {
            char text[48];
            snprintf(text, sizeof(text), "error: duplicate route %d\n", line_no);
            buf_append_str(out, text);
        }
    }
    buf_free(&line);
}

static void respond_routed(const Trie *routes, const Request *req, const StrVec *segs, Buf *out) {
    StrVec decoded;
    sv_init(&decoded);
    for (size_t i = 0; i < segs->len; i++) {
        char *d = path_decode_segment(segs->items[i]);
        sv_push(&decoded, d, strlen(d));
        free(d);
    }
    const char *method = strcmp(req->method, "HEAD") == 0 ? "GET" : req->method;
    Match m;
    if (trie_lookup(routes, method, &decoded, &m)) {
        output_match(out, &m);
        match_free(&m);
    } else {
        StrVec allowed;
        sv_init(&allowed);
        trie_matching_methods(routes, &decoded, &allowed);
        if (allowed.len == 0) {
            buf_append_str(out, "404");
        } else {
            output_allow(out, &allowed);
        }
        sv_free(&allowed);
    }
    sv_free(&decoded);
}

static void respond(const Trie *routes, const Request *req, Buf *out) {
    if (req->reason != NULL) {
        buf_append_str(out, "400 ");
        buf_append_str(out, req->reason);
    } else if (!path_valid_percent(req->path)) {
        buf_append_str(out, "400 bad percent-encoding");
    } else {
        StrVec segs;
        sv_init(&segs);
        char *norm = path_normalize(req->path, &segs);
        if (strcmp(norm, req->path) != 0) {
            buf_append_str(out, "301 Location: ");
            buf_append_str(out, norm);
        } else {
            respond_routed(routes, req, &segs, out);
        }
        free(norm);
        sv_free(&segs);
    }
    buf_push(out, '\n');
}

static char *read_all(size_t *len_out) {
    Buf data;
    buf_init(&data);
    char chunk[4096];
    size_t got;
    while ((got = fread(chunk, 1, sizeof(chunk), stdin)) > 0) {
        buf_append(&data, chunk, got);
    }
    *len_out = data.len;
    return data.data;
}

int main(void) {
    size_t len = 0;
    char *data = read_all(&len);
    Reader reader;
    reader_init(&reader, data, len);
    Trie routes;
    trie_init(&routes);
    Buf out;
    buf_init(&out);
    load_table(&reader, &routes, &out);
    Request req;
    while (reader_next_request(&reader, &req)) {
        respond(&routes, &req, &out);
        request_free(&req);
    }
    fwrite(out.data, 1, out.len, stdout);
    buf_free(&out);
    trie_free(&routes);
    free(data);
    return 0;
}
