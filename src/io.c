#include "io.h"
#include <stdio.h>
#include <string.h>
#include <ctype.h>

void normalize_lower_alpha(char* s) {
    char* w = s;
    for (char* p = s; *p; ++p) {
        if (isalpha((unsigned char)*p)) {
            *w++ = (char)tolower((unsigned char)*p);
        }
    }
    *w = '\0';
}

size_t load_dictionary_file(const char* path, TrieNode* root) {
    FILE* f = fopen(path, "r");
    if (!f) return 0;
    char line[256];
    size_t count = 0;
    while (fgets(line, sizeof line, f)) {
        line[strcspn(line, "\r\n")] = '\0';
        normalize_lower_alpha(line);
        if (line[0]) { trie_insert(root, line); count++; }
    }
    fclose(f);
    return count;
}

static void collect_all(FILE* out, TrieNode* node, char* buf, int depth) {
    if (!node) return;
    if (node->isEnd) { buf[depth] = '\0'; fprintf(out, "%s\n", buf); }
    for (int i = 0; i < ALPHABET_SIZE; i++) {
        if (node->children[i]) {
            buf[depth] = (char)('a' + i);
            collect_all(out, node->children[i], buf, depth+1);
        }
    }
}

size_t save_dictionary_file(const char* path, TrieNode* root) {
    FILE* f = fopen(path, "w");
    if (!f) return 0;
    char buf[128];
    collect_all(f, root, buf, 0);
    fclose(f);
    return 1;
}
