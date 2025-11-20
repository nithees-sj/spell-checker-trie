#ifndef IO_H
#define IO_H
#include "trie.h"
#include <stddef.h>

size_t load_dictionary_file(const char* path, TrieNode* root);
size_t save_dictionary_file(const char* path, TrieNode* root);
void   normalize_lower_alpha(char* s);

#endif
