#ifndef AUTH_H
#define AUTH_H
#include <stdbool.h>
#include <stddef.h>

typedef struct {
    char username[64];
    char hash[160];   // room for crypt(3) SHA-512 hash string
} UserRecord;

bool   auth_register(const char* db_path, const char* username, const char* password);
bool   auth_login(const char* db_path, const char* username, const char* password);
size_t auth_count(const char* db_path);

#endif
