#include "suggest.h"
#include <string.h>

static int to_idx(char c) {
    if (c >= 'A' && c <= 'Z') c = (char)(c - 'A' + 'a');
    return (c >= 'a' && c <= 'z') ? (c - 'a') : -1;
}

static size_t dfs_prefix_limit(TrieNode* node,
                               char* buf, int depth,
                               void (*emit)(const char*),
                               size_t max_results, size_t already_out) {
    size_t out = already_out;
    if (!node || out >= max_results) return out;
    if (node->isEnd) { buf[depth] = '\0'; emit(buf); if (++out >= max_results) return out; }
    for (int i = 0; i < ALPHABET_SIZE && out < max_results; i++) {
        if (node->children[i]) {
            buf[depth] = (char)('a' + i);
            out = dfs_prefix_limit(node->children[i], buf, depth+1, emit, max_results, out);
        }
    }
    return out;
}

static size_t emit_prefix_limited(const char* query, TrieNode* root,
                                  void (*emit)(const char*), size_t max_results) {
    TrieNode* cur = root;
    char buf[128];
    int depth = 0;
    for (const char* p = query; *p; ++p) {
        int k = to_idx(*p);
        if (k < 0) continue;
        if (!cur->children[k]) return 0;
        cur = cur->children[k];
        buf[depth++] = (char)('a' + k);
        if (depth >= (int)sizeof(buf)-1) break;
    }
    return dfs_prefix_limit(cur, buf, depth, emit, max_results, 0);
}

size_t suggest_words(const char* query, TrieNode* root,
                     void (*emit)(const char*), size_t max_results) {
    size_t out = 0;

    // 1) prefix suggestions
    out += emit_prefix_limited(query, root, emit, max_results);
    if (out >= max_results) return out;

    // 2) edits-1 filtered by trie
    char buf[128];
    const char* s = query;
    size_t L = strlen(s);

    #define TRY_EMIT(CAND) \
        do { if (out < max_results && trie_search(root, (CAND))) { emit((CAND)); out++; if (out >= max_results) return out; } } while(0)

    // deletions
    for (size_t i = 0; i < L; i++) {
        size_t k = 0;
        for (size_t j = 0; j < L; j++) if (j != i) buf[k++] = s[j];
        buf[k] = '\0';
        TRY_EMIT(buf);
    }
    // transposes
    if (L >= 2 && L + 1 <= sizeof(buf)) {
        for (size_t i = 0; i + 1 < L; i++) {
            memcpy(buf, s, L + 1);
            char t = buf[i]; buf[i] = buf[i+1]; buf[i+1] = t;
            TRY_EMIT(buf);
        }
    }
    // replacements
    if (L + 1 <= sizeof(buf)) {
        for (size_t i = 0; i < L; i++) {
            memcpy(buf, s, L + 1);
            for (int c = 0; c < ALPHABET_SIZE; c++) {
                buf[i] = (char)('a' + c);
                TRY_EMIT(buf);
            }
        }
    }
    // insertions
    if (L + 2 <= sizeof(buf)) {
        for (size_t i = 0; i <= L; i++) {
            for (int c = 0; c < ALPHABET_SIZE; c++) {
                size_t k = 0;
                for (size_t j = 0; j < i; j++) buf[k++] = s[j];
                buf[k++] = (char)('a' + c);
                for (size_t j = i; j < L; j++) buf[k++] = s[j];
                buf[k] = '\0';
                TRY_EMIT(buf);
            }
        }
    }
    #undef TRY_EMIT

    return out;
}
