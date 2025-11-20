#ifndef TRIE_H
#define TRIE_H
#include <stdbool.h>

#define ALPHABET_SIZE 26

typedef struct TrieNode {
    struct TrieNode* children[ALPHABET_SIZE];
    bool isEnd;
} TrieNode;

TrieNode* trie_create_node(void);
void      trie_insert(TrieNode* root, const char* word);
bool      trie_search(TrieNode* root, const char* word);
bool      trie_delete(TrieNode** root_ref, const char* word);
void      trie_list_with_prefix(TrieNode* root, const char* prefix,
                                void (*emit)(const char*));
void      trie_free(TrieNode* root);

#endif
