# Compiler_CITU

A multi-stage compiler for the **Citu (C ITU)** procedural programming language, written in object-oriented C++17 using a table-driven LL(1) parser and file-based inter-stage communication.

**Author:** Ammar Khan  
**Roll Number:** BSCS23059

## Language Overview (Citu v2.0)

Every Citu program begins with `shuru` and ends with `khatam`. Citu v2.0 supports:

- **Built-in Data Types:** `int`, `float`, `bool` (`true`/`false`), `char`, and `string`
- **Custom Struct Types:** `banawat` composite types with dot (`.`) member access (e.g., `banawat dog { int age; string name; }`)
- **Keyword Assignment:** `meidalo` replaces `=` for all variable and struct-field assignments
- **Control Flow:** `agar` / `warna` conditionals, `jabtak` while-loops, and `karo` for-loops with `jiswaqttaq` conditions and `zaidakaro` (`i++`) / `kamkaro` (`i--`) updates
- **I/O & Comments:** `padho(...)` for input, `likho(...)` for output, and `#` single-line comments

### Example Program

```text
shuru
    # Define a custom dog struct
    banawat dog {
        int age;
        string name;
    }

    dog pet;
    pet.age meidalo 4;
    pet.name meidalo "Buddy";
    likho(pet.name);

    karo (int i meidalo 0; jiswaqttaq i < 5; zaidakaro) {
        likho(i);
    }
khatam
```

## Compiler Architecture

Each compiler stage is a standalone C++17 executable inheriting from `citu::CompilerStage` (defined in `citu_common.h`) and communicating strictly through text files in `output/`. Every stage enforces a **delete-on-failure** contract—removing its own target output file on error or missing upstream input so stale artifacts can never propagate.

| Stage | Executable | Input File(s) | Output File | Status |
| :--- | :--- | :--- | :--- | :--- |
| Lexical Analyzer | `lexer` | `<file>.citu` | `output/tokens.txt` | Done |
| Syntax Analyzer (LL(1)) | `parser` | `output/tokens.txt` | `output/parse_tree.txt` | In Progress |
| Semantic Analyzer | `semantic` | `output/parse_tree.txt` | `output/symbol_table.txt` | Planned |
| Intermediate Code Generator | `code_generator` | `output/parse_tree.txt`, `output/symbol_table.txt` | `output/intermediate.txt` | Planned |

### Intermediate File Formats

- **`tokens.txt`**: `TOKEN_TYPE | LEXEME | LINE_NUMBER` (pipe-safe splitting on first and last `|`).
- **`parse_tree.txt`**: Depth-prefixed LL(1) parse tree (`DEPTH | NON_TERMINAL` and `DEPTH | TOKEN_TYPE | LEXEME | LINE_NUMBER`).
- **`symbol_table.txt`**: Unified table `KIND | NAME | DATA_TYPE | SCOPE | OFFSET | LINE_NUMBER` storing global variables, numbered `karo_N` loop scopes, and `banawat` struct fields with 0-based slot-index offsets.
- **`intermediate.txt`**: Strict Three-Address Code (TAC) with slot-index offset addressing (`pet[0] = 4`, `t1 = pet[1]`).

## Project Structure

```text
Compiler_CITU/
├── src/
│   ├── citu_common.h          # Shared structs, FileIO, and CompilerStage base class
│   ├── lexer.cpp              # OOP lexical analyzer
│   ├── parser.cpp             # OOP table-driven LL(1) syntax analyzer
│   ├── semantic.cpp           # Scoped semantic analyzer (planned)
│   └── code_generator.cpp     # Offset-addressed TAC generator (planned)
├── build/                     # Compiled stage binaries
├── output/                    # Generated intermediate .txt files
├── doc/                       # Grammar, examples, data structures, and file format specs
└── test/                      # Sample .citu test programs
```

## Build & Run

Compile with any C++17 compiler (`g++`):

```bash
mkdir -p build
g++ -std=c++17 -Wall -Wextra src/lexer.cpp -o build/lexer
g++ -std=c++17 -Wall -Wextra src/parser.cpp -o build/parser
```

Run the pipeline stage by stage:

```bash
./build/lexer test/test1.citu
./build/parser output/tokens.txt          # add --verbose to print FIRST/FOLLOW, table, and trace
```

## Documentation

All Phase 1 specification documents are located in `doc/`:
- **Grammar Specification** (`Citu_Grammar_Updated`) — lexical rules, keywords, and EBNF grammar for Citu v2.0
- **Example Programs** (`Citu_Example_Programs`) — sample `.citu` programs exercising structs, loops, conditionals, and all data types
- **Data Structures Documentation** (`data_structures`) — LL(1) transformations, C++ STL structures, scoped symbol table, struct table, and AST
- **Intermediate File Format Specification** (`intermediate_file_format`) — exact schemas for all inter-stage files and the delete-on-failure contract
