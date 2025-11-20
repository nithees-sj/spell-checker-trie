#define _XOPEN_SOURCE
#include "auth.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <unistd.h>
#include <time.h>
#include <crypt.h>   // for crypt(3)

/* Generate a random salt for SHA-512 crypt: "$6$<16chars>$" */
static void make_salt(char* out, size_t outsz) {
    static const char tbl[] =
        "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789./";
    size_t pos = 0;
    if (outsz < 4) { if (outsz) out[0] = '\0'; return; }
    out[pos++] = '$'; out[pos++] = '6'; out[pos++] = '$';
    srand((unsigned)time(NULL) ^ (unsigned)getpid());
    for (int i = 0; i < 16 && pos + 2 < outsz; i++)
        out[pos++] = tbl[rand() % (int)(sizeof(tbl)-1)];
    if (pos + 1 < outsz) out[pos++] = '$';
    out[pos] = '\0';
}

static int read_line(FILE* f, char* buf, size_t n) {
    if (!fgets(buf, n, f)) return 0;
    buf[strcspn(buf, "\r\n")] = '\0';
    return 1;
}

static int user_fetch(const char* db_path, const char* username,
                      char* out_hash, size_t out_hash_sz) {
    FILE* f = fopen(db_path, "r");
    if (!f) return 0;
    char line[512];
    int found = 0;
    while (read_line(f, line, sizeof line)) {
        char* colon = strchr(line, ':');
        if (!colon) continue;
        *colon = '\0';
        const char* name = line;
        const char* hash = colon + 1;
        if (strcmp(name, username) == 0) {
            if (out_hash && out_hash_sz) {
                strncpy(out_hash, hash, out_hash_sz - 1);
                out_hash[out_hash_sz - 1] = '\0';
            }
            found = 1;
            break;
        }
    }
    fclose(f);
    return found;
}

bool auth_register(const char* db_path, const char* username, const char* password) {
    if (!username || !password || !*username || !*password) return false;
    if (strchr(username, ':')) return false;  // keep "username:hash" format simple
    if (user_fetch(db_path, username, NULL, 0)) return false; // no duplicates

    char salt[40];
    make_salt(salt, sizeof salt);

    char* hash = crypt(password, salt);   // salted SHA-512 ($6$)
    if (!hash) return false;

    FILE* f = fopen(db_path, "a");
    if (!f) return false;
    fprintf(f, "%s:%s\n", username, hash);
    fclose(f);
    return true;
}

bool auth_login(const char* db_path, const char* username, const char* password) {
    if (!username || !password) return false;
    char stored[200];
    if (!user_fetch(db_path, username, stored, sizeof stored)) return false;

    // Verify by crypt() using stored hash as the "salt+params"
    char* calc = crypt(password, stored);
    if (!calc) return false;
    return strcmp(calc, stored) == 0;
}

size_t auth_count(const char* db_path) {
    FILE* f = fopen(db_path, "r");
    if (!f) return 0;
    size_t n = 0;
    char line[512];
    while (fgets(line, sizeof line, f)) n++;
    fclose(f);
    return n;
}
