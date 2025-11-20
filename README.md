# Spell Checker (C, Terminal)

A terminal-based spell checker application with user login, dictionary management, and word correction powered by trie data structure.

---

## Instructions to RUN

**Prerequisites**
- GCC or any standard C compiler (Linux, macOS, Windows MinGW, WSL, etc.)
    - Linux: `sudo apt install build-essential` or `sudo pacman -S base-devel gcc`
    - macOS: `xcode-select --install`
    - Windows: Install [MinGW](http://www.mingw.org/) or use WSL
- Make utility (optional but recommended)
- [Optional] libxcrypt (Linux, for password hashing)

**Setup**

git clone https://github.com/nithees-sj/spell-checker-trie.git
cd spell-checker-trie

Create required folders and files
mkdir -p data/history
touch data/dictionary.txt data/users.db

Add words to your dictionary (one per line)
echo -e "apple\nbanana\nreceive\ntomorrow\nlibrary\nrestaurant" > data/dictionary.txt

**Build the project**

make clean
make

_If you don’t have make, compile manually:_

gcc -o spell_checker src/*.c -Iinclude -lcrypt


**Run the program**

./spell_checker


---

## Features

- **User Authentication & History**
  - Secure registration and login; passwords masked & hashed
  - User action logs with timestamp (CSV and LOG files)
- **Dictionary Management**
  - Search, add, remove words with duplicate/add/remove checks
  - “Already in the dictionary” and “word does not exist” alerts
- **Spell Correction & Suggestions**
  - Spell corrector: replaces unknown words with best suggestion
  - Only non-dictionary words corrected; known words preserved
  - Corrections are *highlighted* inline with asterisks
  - Suggestion feature for query terms
- **Trie Data Structure**
  - Efficient in-memory word search, prefix search, suggestion, and correction
- **Terminal Usability**
  - Passwords hidden during input (`*` masking)
  - User-driven, menu-based CLI

---

## Explanation of Project Files

- **src/main.c**  
  Main program logic, CLI menu, authentication, history, correction, and user interaction.

- **src/trie.c, include/trie.h**  
  Trie structure and functions: insert, search, delete, prefix-based suggestion.

- **src/io.c, include/io.h**  
  Dictionary file loader/saver – handles reading/writing `data/dictionary.txt`.

- **src/suggest.c, include/suggest.h**  
  Word suggestion logic for corrections and recommendations.

- **src/auth.c, include/auth.h**  
  User registration/login, password masking and hashing.

- **data/dictionary.txt**  
  Primary wordlist (one word per line) for corrections and suggestions.

- **data/users.db**  
  User credential database (usernames and password hashes).

- **data/history/**  
  Contains per-user log files:
    - `user.log` — readable, timestamped user history
    - `user.csv` — CSV user history for analysis

- **Makefile**  
  Build automation for compiling all project files.

---

## Notes

- Project works in any standard C environment, including Linux, Windows (MinGW), and macOS.
- For larger word coverage, load more words into dictionary.txt.
- Project is modular; extend with API-based suggestions or network dictionaries if needed.

