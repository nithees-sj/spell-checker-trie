#include "trie.h"
#include <ctype.h>
#include <stdlib.h>

static inline int idx(char c) {
    c = (char)tolower((unsigned char)c);
    return (c >= 'a' && c <= 'z') ? (c - 'a') : -1;
}

static int node_is_empty(TrieNode* n) {
    for (int i = 0; i < ALPHABET_SIZE; i++)
        if (n->children[i]) return 0;
    return 1;
}

TrieNode* trie_create_node(void) {
    TrieNode* n = (TrieNode*)calloc(1, sizeof(TrieNode));
    return n;
}

void trie_insert(TrieNode* root, const char* word) {
    TrieNode* cur = root;
    for (const char* p = word; *p; ++p) {
        int k = idx(*p);
        if (k < 0) continue;
        if (!cur->children[k]) cur->children[k] = trie_create_node();
        cur = cur->children[k];
    }
    cur->isEnd = true;
}

bool trie_search(TrieNode* root, const char* word) {
    TrieNode* cur = root;
    for (const char* p = word; *p; ++p) {
        int k = idx(*p);
        if (k < 0) continue;
        if (!cur->children[k]) return false;
        cur = cur->children[k];
    }
    return cur && cur->isEnd;
}

static TrieNode* delete_rec(TrieNode* node, const char* key, int depth) {
    if (!node) return NULL;
    if (key[depth] == '\0') {
        node->isEnd = false;
        if (node_is_empty(node)) { free(node); return NULL; }
        return node;
    }
    int k = idx(key[depth]);
    if (k >= 0) node->children[k] = delete_rec(node->children[k], key, depth+1);
    if (!node->isEnd && node_is_empty(node)) { free(node); return NULL; }
    return node;
}

bool trie_delete(TrieNode** root_ref, const char* word) {
    *root_ref = delete_rec(*root_ref, word, 0);
    return !trie_search(*root_ref, word);
}

static void dfs_emit(TrieNode* node, char* buf, int depth, void (*emit)(const char*)) {
    if (!node) return;
    if (node->isEnd) { buf[depth] = '\0'; emit(buf); }
    for (int i = 0; i < ALPHABET_SIZE; i++) {
        if (node->children[i]) {
            buf[depth] = (char)('a' + i);
            dfs_emit(node->children[i], buf, depth+1, emit);
        }
    }
}

void trie_list_with_prefix(TrieNode* root, const char* prefix, void (*emit)(const char*)) {
    TrieNode* cur = root;
    char buf[128];
    int depth = 0;
    for (const char* p = prefix; *p; ++p) {
        int k = idx(*p);
        if (k < 0) continue;
        if (!cur->children[k]) return;
        cur = cur->children[k];
        buf[depth++] = (char)('a' + k);
        if (depth >= (int)sizeof(buf)-1) break;
    }
    dfs_emit(cur, buf, depth, emit);
}

void trie_free(TrieNode* node) {
    if (!node) return;
    for (int i = 0; i < ALPHABET_SIZE; i++) trie_free(node->children[i]);
    free(node);
}
