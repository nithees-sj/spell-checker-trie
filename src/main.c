#define _XOPEN_SOURCE 700
#define _DEFAULT_SOURCE

#include <stdio.h>
#include <string.h>
#include <ctype.h>
#include <time.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <unistd.h>
#include <termios.h>
#include <fcntl.h>
#include "trie.h"
#include "io.h"
#include "suggest.h"
#include "auth.h"

static void print_word(const char* w) { puts(w); }
static void flush_stdin(void) { int ch; while ((ch = getchar()) != '\n' && ch != EOF) {} }

static int ensure_dir(const char* path) {
    struct stat st;
    if (stat(path, &st) == 0) return S_ISDIR(st.st_mode) ? 1 : 0;
    return mkdir(path, 0777) == 0;
}

// --- Masked password input using termios ---
static int get_password_masked(char* buf, size_t buf_len, const char* prompt) {
    if (!buf || buf_len < 2) return -1;
    struct termios oldt, newt;
    int fd = fileno(stdin);
    if (fd < 0) return -1;
    if (tcgetattr(fd, &oldt) != 0) return -1;
    newt = oldt;
    newt.c_lflag &= ~(ICANON | ECHO);   // raw-ish, no echo
    newt.c_cc[VTIME] = 0;
    newt.c_cc[VMIN]  = 1;
    if (tcsetattr(fd, TCSANOW, &newt) != 0) return -1;

    int len = 0;
    int ch;
    fputs(prompt ? prompt : "Password: ", stdout);
    fflush(stdout);
    while ((ch = getchar()) != '\n' && ch != '\r' && ch != EOF) {
        if ((ch == 127 || ch == 8)) { // Backspace/DEL
            if (len > 0) {
                len--;
                fputs("\b \b", stdout);
                fflush(stdout);
            }
            continue;
        }
        if (len + 1 < (int)buf_len) { // leave room for '\0'
            buf[len++] = (char)ch;
            fputc('*', stdout);
            fflush(stdout);
        } else {
            // consume extra but don't store
        }
    }
    buf[len] = '\0';
    fputc('\n', stdout);

    // restore terminal
    tcsetattr(fd, TCSANOW, &oldt);
    return len;
}

// --- Timestamp helpers ---
static void now_local_timestamp(char ts_buf[32]) {
    time_t now = time(NULL);
    struct tm lt;
    localtime_r(&now, &lt);
    strftime(ts_buf, 32, "%Y-%m-%dT%H:%M:%S", &lt);
}

// Escape CSV field by doubling quotes and wrapping in quotes
static void csv_escape(const char* in, char* out, size_t outsz) {
    size_t j = 0;
    out[0] = '"'; j = 1;
    for (size_t i = 0; in && in[i] && j + 2 < outsz; i++) {
        if (in[i] == '"') {
            if (j + 2 >= outsz) break;
            out[j++] = '"';
            out[j++] = '"';
        } else {
            out[j++] = in[i];
        }
    }
    if (j + 2 < outsz) {
        out[j++] = '"';
        out[j] = '\0';
    } else {
        out[outsz - 1] = '\0';
    }
}

// --- Per-user history (with timestamps) ---
static void history_append(const char* username, const char* action, const char* detail) {
    if (!username || !*username) return;
    if (!ensure_dir("data/history")) return;

    char log_path[256], csv_path[256];
    snprintf(log_path, sizeof log_path, "data/history/%s.log", username);
    snprintf(csv_path, sizeof csv_path, "data/history/%s.csv", username);

    char ts[32];
    now_local_timestamp(ts);

    // Human-readable log
    FILE* flog = fopen(log_path, "a");
    if (flog) {
        fprintf(flog, "[%s] %s: %s\n", ts, action ? action : "-", detail ? detail : "-");
        fclose(flog);
    }

    // CSV log: time,action,detail
    FILE* fcsv = fopen(csv_path, "a");
    if (fcsv) {
        char act_esc[256], det_esc[512];
        csv_escape(action ? action : "-", act_esc, sizeof act_esc);
        csv_escape(detail ? detail : "-", det_esc, sizeof det_esc);
        fprintf(fcsv, "%s,%s,%s\n", ts, act_esc, det_esc);
        fclose(fcsv);
    }
}

static void history_show(const char* username) {
    if (!username || !*username) { puts("No history for guest."); return; }
    char path[256];
    snprintf(path, sizeof path, "data/history/%s.log", username);
    FILE* f = fopen(path, "r");
    if (!f) { puts("No history yet."); return; }
    char line[512];
    while (fgets(line, sizeof line, f)) fputs(line, stdout);
    fclose(f);
}

// --- Lowercase-only normalization used for search/suggest/add/remove
extern void normalize_lower_alpha(char*);

// ---- Suggest output de-dup guard (per-run) ----
typedef struct {
    char seen[64][128]; // up to 64 unique suggestions per run
    int count;
} DedupSet;

static int dedup_seen(DedupSet* s, const char* w) {
    for (int i = 0; i < s->count; i++) {
        if (strcmp(s->seen[i], w) == 0) return 1;
    }
    if (s->count < 64) {
        strncpy(s->seen[s->count], w, sizeof s->seen[0] - 1);
        s->seen[s->count][sizeof s->seen[0] - 1] = '\0';
        s->count++;
    }
    return 0;
}

static DedupSet g_sug_dedup;

static void print_word_dedup(const char* w) {
    if (!dedup_seen(&g_sug_dedup, w)) {
        puts(w);
    }
}

// Corrector helpers: choose first suggestion only for unknown tokens
typedef struct { char* out; int got; } FirstCap;
static FirstCap g_first;

static void emit_take_first(const char* w) {
    if (!g_first.got) {
        strncpy(g_first.out, w, 128);
        g_first.out[127] = '\0';
        g_first.got = 1;
    }
}

static int find_first_suggestion(TrieNode* root, const char* token, char out[128]) {
    char tmp[128] = {0};
    g_first.out = tmp; g_first.got = 0;
    suggest_words(token, root, emit_take_first, 1);
    if (g_first.got) { strncpy(out, tmp, 128); out[127] = '\0'; return 1; }
    return 0;
}

// Corrector: replace only unknown tokens; print a single line where corrected tokens are wrapped with '*'.
static void correct_sentence(TrieNode* root, const char* sentence) {
    char buf[512]; strncpy(buf, sentence, sizeof buf - 1); buf[sizeof buf - 1] = '\0';

    // Single output line with highlights
    char out[2048]; size_t out_len = 0;

    char token[128]; size_t i = 0;
    while (buf[i]) {
        if (isalpha((unsigned char)buf[i])) {
            // Extract a token
            size_t k = 0;
            while (buf[i] && isalpha((unsigned char)buf[i]) && k + 1 < sizeof token) token[k++] = buf[i++];
            token[k] = '\0';

            // normalize to lowercase
            char cleaned[128]; strncpy(cleaned, token, sizeof cleaned); cleaned[sizeof cleaned - 1] = '\0';
            for (char* p = cleaned; *p; ++p) *p = (char)tolower((unsigned char)*p);

            const char* emit = NULL;
            char replacement[128];
            int was_corrected = 0;

            if (cleaned[0] && trie_search(root, cleaned)) {
                emit = cleaned; // known word: keep
            } else if (cleaned[0] && find_first_suggestion(root, cleaned, replacement)) {
                emit = replacement; // unknown: corrected
                was_corrected = 1;
            } else {
                emit = cleaned; // unknown, no suggestion: keep
            }

            size_t elen = strlen(emit);

            // Append to out; wrap corrected tokens with '*'
            if (was_corrected) {
                if (out_len + elen + 3 < sizeof out) {
                    out[out_len++] = '*';
                    memcpy(out + out_len, emit, elen);
                    out_len += elen;
                    out[out_len++] = '*';
                }
            } else {
                if (out_len + elen + 1 < sizeof out) {
                    memcpy(out + out_len, emit, elen);
                    out_len += elen;
                }
            }
        } else {
            // Non-alpha: copy as-is
            if (out_len + 1 < sizeof out) out[out_len++] = buf[i];
            i++;
        }
    }
    out[out_len] = '\0';
    puts(out);
}

int main(void) {
    const char* users_db = "data/users.db";
    char current_user[64] = "";

    // --- Authentication gate ---
    for (;;) {
        printf("\nAuth: 0) Register  9) Login  7) Continue without login\n> ");
        int a = 0; if (scanf("%d", &a) != 1) return 0;
        char u[64], p[128];
        if (a == 0) {
            printf("New username: "); scanf("%63s", u);
            flush_stdin();
            if (get_password_masked(p, sizeof p, "New password: ") <= 0) { puts("Password read failed."); continue; }
            if (auth_register(users_db, u, p)) { puts("Registered."); history_append(u, "REGISTER", "User registered"); }
            else puts("Register failed.");
        } else if (a == 9) {
            printf("Username: "); scanf("%63s", u);
            flush_stdin();
            if (get_password_masked(p, sizeof p, "Password: ") <= 0) { puts("Password read failed."); continue; }
            if (auth_login(users_db, u, p)) { puts("Login OK."); strncpy(current_user, u, sizeof current_user - 1); current_user[sizeof current_user - 1] = '\0'; history_append(current_user, "LOGIN", "User logged in"); break; }
            else puts("Login failed.");
        } else if (a == 7) { puts("Continuing without login."); break; }
        flush_stdin();
    }

    // --- Spell checker initialization ---
    TrieNode* root = trie_create_node();
    size_t loaded = load_dictionary_file("data/dictionary.txt", root);
    printf("Loaded %zu words.\n", loaded);
    if (current_user[0]) {
        history_append(current_user, "LOAD", loaded ? "dictionary.txt loaded" : "dictionary.txt empty or missing");
    }

    // --- Spell checker menu ---
    for (;;) {
        if (current_user[0]) printf("\n1) Search  2) Prefix  3) Suggest  4) Add  5) Remove  6) Corrector  7) Exit  8) History\n> ");
        else                 printf("\n1) Search  2) Prefix  3) Suggest  4) Add  5) Remove  6) Corrector  7) Exit\n> ");
        int choice = 0; if (scanf("%d", &choice) != 1) break;

        char word[512];

        if (choice == 1) {
            printf("Word: "); scanf("%511s", word);
            char tmp[512]; strncpy(tmp, word, sizeof tmp); tmp[sizeof tmp - 1] = '\0';
            normalize_lower_alpha(tmp);
            int found = trie_search(root, tmp);
            printf(found ? "Found\n" : "Not found\n");
            if (current_user[0]) history_append(current_user, "SEARCH", found ? tmp : "NOT_FOUND");
        } else if (choice == 2) {
            printf("Prefix: "); scanf("%511s", word);
            char tmp[512]; strncpy(tmp, word, sizeof tmp); tmp[sizeof tmp - 1] = '\0';
            normalize_lower_alpha(tmp);
            if (current_user[0]) history_append(current_user, "PREFIX", tmp);
            trie_list_with_prefix(root, tmp, print_word);
        } else if (choice == 3) {
            printf("Query: "); scanf("%511s", word);
            char tmp[512]; strncpy(tmp, word, sizeof tmp); tmp[sizeof tmp - 1] = '\0';
            normalize_lower_alpha(tmp);
            if (current_user[0]) history_append(current_user, "SUGGEST", tmp);
            memset(&g_sug_dedup, 0, sizeof g_sug_dedup);
            suggest_words(tmp, root, print_word_dedup, 20);
        } else if (choice == 4) {
            printf("Add word: "); scanf("%511s", word);
            normalize_lower_alpha(word);
            if (word[0]) {
                if (trie_search(root, word)) {
                    puts("Already in the dictionary.");
                    if (current_user[0]) history_append(current_user, "ADD_DUP", word);
                } else {
                    trie_insert(root, word);
                    save_dictionary_file("data/dictionary.txt", root);
                    puts("Added and saved.");
                    if (current_user[0]) history_append(current_user, "ADD", word);
                }
            }
        }  else if (choice == 5) {
    printf("Remove word: "); scanf("%511s", word);
    normalize_lower_alpha(word);

    if (!word[0]) {
        puts("Please enter a valid word.");
        if (current_user[0]) history_append(current_user, "REMOVE", "EMPTY_INPUT");
    } else if (!trie_search(root, word)) {
        // Not in dictionary: inform user, do NOT save
        puts("The word does not exist in the dictionary.");
        if (current_user[0]) history_append(current_user, "REMOVE_MISSING", word);
    } else {
        // Present: proceed to delete and save
        int ok = trie_delete(&root, word);
        if (ok) {
            save_dictionary_file("data/dictionary.txt", root);
            puts("Removed and saved.");
            if (current_user[0]) history_append(current_user, "REMOVE", word);
        } else {
            // Defensive fallback in case trie_delete reports failure
            puts("The word does not exist in the dictionary.");
            if (current_user[0]) history_append(current_user, "REMOVE_MISSING", word);
        }
    }
}
 else if (choice == 6) {
            // consume one pending newline left by previous scanf, if any
            int ch = getchar();
            if (ch != '\n' && ch != EOF) ungetc(ch, stdin);

            printf("Enter sentence: ");
            if (fgets(word, sizeof word, stdin)) {
                word[strcspn(word, "\r\n")] = '\0';
                if (current_user[0]) history_append(current_user, "CORRECTOR_IN", word);
                correct_sentence(root, word);
                if (current_user[0]) history_append(current_user, "CORRECTOR_OUT", "Printed corrected sentence with inline highlights");
            }
        } else if (choice == 7) {
            if (current_user[0]) history_append(current_user, "EXIT", "User exited");
            break;
        } else if (choice == 8) {
            if (current_user[0]) {
                history_append(current_user, "HISTORY", "Viewed history");
                history_show(current_user);
            } else {
                puts("No history for guest.");
            }
        }
        flush_stdin();
    }

    trie_free(root);
    return 0;
}
