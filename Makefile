CC = gcc
CFLAGS = -std=c17 -Wall -Wextra -O2 -Iinclude
SRC = src/main.c src/trie.c src/io.c src/suggest.c src/auth.c
BIN = spell_checker
LIBS = -lcrypt

all: $(BIN)

$(BIN): $(SRC)
	$(CC) $(CFLAGS) $(SRC) $(LIBS) -o $(BIN)

clean:
	rm -f $(BIN)
