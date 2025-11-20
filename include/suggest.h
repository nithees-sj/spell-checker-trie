#ifndef SUGGEST_H
#define SUGGEST_H
#include "trie.h"
#include <stddef.h>

size_t suggest_words(const char* query, TrieNode* root,
                     void (*emit)(const char*), size_t max_results);

#endif
