#include "trie.h"

#include <stdlib.h>
#include <string.h>

typedef enum { SEG_STATIC, SEG_PARAM, SEG_WILD } SegKind;

static Node *node_new(void) {
    Node *n = xmalloc(sizeof(Node));
    memset(n, 0, sizeof(Node));
    return n;
}

static void entries_free(EntryList *list) {
    for (size_t i = 0; i < list->len; i++) {
        free(list->items[i].method);
        free(list->items[i].handler);
        sv_free(&list->items[i].names);
    }
    free(list->items);
}

static void node_free(Node *n) {
    if (n == NULL) {
        return;
    }
    for (size_t i = 0; i < n->static_len; i++) {
        free(n->static_keys[i]);
        node_free(n->static_nodes[i]);
    }
    free(n->static_keys);
    free(n->static_nodes);
    node_free(n->param);
    entries_free(&n->exact);
    entries_free(&n->wild);
    free(n);
}

void trie_init(Trie *t) {
    t->root = node_new();
    sv_init(&t->methods);
}

void trie_free(Trie *t) {
    node_free(t->root);
    sv_free(&t->methods);
}

static const Entry *find_entry(const EntryList *list, const char *method) {
    for (size_t i = 0; i < list->len; i++) {
        if (strcmp(list->items[i].method, method) == 0) {
            return &list->items[i];
        }
    }
    return NULL;
}

static Node *static_child(Node *n, const char *key, size_t len, int create) {
    for (size_t i = 0; i < n->static_len; i++) {
        if (strlen(n->static_keys[i]) == len && memcmp(n->static_keys[i], key, len) == 0) {
            return n->static_nodes[i];
        }
    }
    if (!create) {
        return NULL;
    }
    if (n->static_len == n->static_cap) {
        n->static_cap = n->static_cap == 0 ? 4 : n->static_cap * 2;
        n->static_keys = xrealloc(n->static_keys, n->static_cap * sizeof(char *));
        n->static_nodes = xrealloc(n->static_nodes, n->static_cap * sizeof(Node *));
    }
    n->static_keys[n->static_len] = xdup(key, len);
    n->static_nodes[n->static_len] = node_new();
    return n->static_nodes[n->static_len++];
}

static SegKind kind_of(char first) {
    if (first == ':') {
        return SEG_PARAM;
    }
    return first == '*' ? SEG_WILD : SEG_STATIC;
}

static void add_entry(EntryList *list, const char *method, const char *handler, StrVec *names) {
    if (list->len == list->cap) {
        list->cap = list->cap == 0 ? 2 : list->cap * 2;
        list->items = xrealloc(list->items, list->cap * sizeof(Entry));
    }
    Entry *e = &list->items[list->len++];
    e->method = xdup(method, strlen(method));
    e->handler = xdup(handler, strlen(handler));
    e->names = *names;
    sv_init(names);
}

static void note_method(Trie *t, const char *method) {
    for (size_t i = 0; i < t->methods.len; i++) {
        if (strcmp(t->methods.items[i], method) == 0) {
            return;
        }
    }
    sv_push(&t->methods, method, strlen(method));
}

int trie_insert(Trie *t, const char *method, const char *pattern, const char *handler) {
    StrVec names;
    sv_init(&names);
    Node *cur = t->root;
    int ends_wild = 0;
    size_t n = strlen(pattern);
    size_t start = 0;
    while (start <= n && !ends_wild) {
        const char *slash = memchr(pattern + start, '/', n - start);
        size_t end = slash != NULL ? (size_t)(slash - pattern) : n;
        const char *part = pattern + start;
        size_t len = end - start;
        start = end + 1;
        if (len == 0) {
            continue;
        }
        SegKind kind = kind_of(part[0]);
        if (kind == SEG_WILD) {
            sv_push(&names, part + 1, len - 1);
            ends_wild = 1;
        } else if (kind == SEG_PARAM) {
            sv_push(&names, part + 1, len - 1);
            if (cur->param == NULL) {
                cur->param = node_new();
            }
            cur = cur->param;
        } else {
            cur = static_child(cur, part, len, 1);
        }
    }
    EntryList *list = ends_wild ? &cur->wild : &cur->exact;
    if (find_entry(list, method) != NULL) {
        sv_free(&names);
        return 0;
    }
    add_entry(list, method, handler, &names);
    note_method(t, method);
    return 1;
}

static void fill_match(Match *m, const Entry *e, const StrVec *caps, const char *extra) {
    m->entry = e;
    sv_init(&m->values);
    for (size_t i = 0; i < caps->len; i++) {
        sv_push(&m->values, caps->items[i], strlen(caps->items[i]));
    }
    if (extra != NULL) {
        sv_push(&m->values, extra, strlen(extra));
    }
}

static int node_find(const Node *node, const char *method, const StrVec *segs, size_t i,
                     StrVec *caps, Match *m) {
    if (i == segs->len) {
        const Entry *e = find_entry(&node->exact, method);
        if (e == NULL) {
            return 0;
        }
        fill_match(m, e, caps, NULL);
        return 1;
    }
    const char *seg = segs->items[i];
    Node *child = static_child((Node *)node, seg, strlen(seg), 0);
    if (child != NULL && node_find(child, method, segs, i + 1, caps, m)) {
        return 1;
    }
    if (node->param != NULL) {
        sv_push(caps, seg, strlen(seg));
        int found = node_find(node->param, method, segs, i + 1, caps, m);
        sv_pop(caps);
        if (found) {
            return 1;
        }
    }
    const Entry *e = find_entry(&node->wild, method);
    if (e == NULL) {
        return 0;
    }
    Buf rest;
    buf_init(&rest);
    for (size_t k = i; k < segs->len; k++) {
        if (k > i) {
            buf_push(&rest, '/');
        }
        buf_append_str(&rest, segs->items[k]);
    }
    fill_match(m, e, caps, rest.data);
    buf_free(&rest);
    return 1;
}

int trie_lookup(const Trie *t, const char *method, const StrVec *segs, Match *m) {
    StrVec caps;
    sv_init(&caps);
    int found = node_find(t->root, method, segs, 0, &caps, m);
    sv_free(&caps);
    return found;
}

void match_free(Match *m) {
    sv_free(&m->values);
    m->entry = NULL;
}

void trie_matching_methods(const Trie *t, const StrVec *segs, StrVec *out) {
    for (size_t i = 0; i < t->methods.len; i++) {
        Match m;
        if (trie_lookup(t, t->methods.items[i], segs, &m)) {
            match_free(&m);
            sv_push(out, t->methods.items[i], strlen(t->methods.items[i]));
        }
    }
}
