# Compiler_CITU

A 7-stage compiler for the **Citu (C ITU)** procedural programming language, written in object-oriented C++17 using a table-driven LL(1) parser, machine-independent CFG/liveness optimizer, C11 target backend, and file-based inter-stage communication.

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

Each compiler stage is a standalone C++17 executable inheriting from `citu::CompilerStage` (defined in `src/citu_common.h`) and communicating strictly through files in `output/`. Every stage enforces a **delete-on-failure** contract—removing its own target output file on error or missing upstream input so stale files can never propagate.

| Stage | Executable | Input File(s) | Output File(s) | Status |
| :--- | :--- | :--- | :--- | :--- |
| 1. Lexical Analyzer | `lexer` | `<file>.citu` | `output/tokens.txt` | Done |
| 2. Syntax Analyzer (LL(1)) | `parser` | `output/tokens.txt` | `output/parse_tree.txt` | Done |
| 3. Semantic Analyzer | `semantic` | `output/parse_tree.txt` | `output/symbol_table.txt` | Done |
| 4. Intermediate Code Generator | `code_generator` | `output/parse_tree.txt`, `output/symbol_table.txt` | `output/intermediate.txt` | Done |
| 5. Code Optimizer | `optimizer` | `output/intermediate.txt` | `output/optimized.txt` | Done |
| 6. Target Code Generator | `target_codegen` | `output/optimized.txt`, `output/symbol_table.txt` | `output/target.c` | Done |
| 7. Object Generator & Linker | `linker` | `output/target.c` | `output/program.o`, `output/program` | Done |

### Intermediate & Output File Formats

- **`tokens.txt`**: `TOKEN_TYPE | LEXEME | LINE_NUMBER` (pipe-safe splitting on first and last `|`).
- **`parse_tree.txt`**: Depth-prefixed LL(1) parse tree (`DEPTH | NON_TERMINAL` and `DEPTH | TOKEN_TYPE | LEXEME | LINE_NUMBER`).
- **`symbol_table.txt`**: Unified table `KIND | NAME | DATA_TYPE | SCOPE | OFFSET | LINE_NUMBER` managed by a dedicated `SymbolTable` class covering `global`, `karo_N`, and `block_N` (`agar`/`warna`/`jabtak`) scopes plus `banawat` struct fields with 0-based slot-index offsets.
- **`intermediate.txt`**: Linear Three-Address Code (TAC) with `IF_FALSE` branching and slot-index struct offset addressing (`pet[0] = 4`, `t1 = pet[1]`).
- **`optimized.txt`**: Optimized linear TAC after Basic Block/CFG construction and iterative Constant Folding, Constant/Copy Propagation, Algebraic Simplification & Strength Reduction, Common Subexpression Elimination (CSE), and Unreachable/Live-Variable Dead Code Elimination.
- **`target.c`**: Flat C11 code generated 1-to-1 from optimized TAC with `typedef struct` mappings and inferred temporary types.
- **`program.o` & `program`**: Relocatable ELF object file and linked native Linux executable built via `gcc`.

## Project Structure

```text
Compiler_CITU/
├── Makefile                   # Build, compile, run, CFG, verbose, and clean targets
├── src/
│   ├── citu_common.h          # Shared structs, FileIO, and CompilerStage base class
│   ├── lexer.cpp              # Stage 1: OOP lexical analyzer
│   ├── parser.cpp             # Stage 2: OOP table-driven LL(1) syntax analyzer
│   ├── semantic.cpp           # Stage 3: Scoped semantic analyzer & SymbolTable
│   ├── code_generator.cpp     # Stage 4: Linear TAC generator with struct offsets
│   ├── optimizer.cpp          # Stage 5: Basic Blocks/CFG & machine-independent optimizer
│   ├── target_codegen.cpp     # Stage 6: Low-level C11 target code generator
│   └── linker.cpp             # Stage 7: Object file (.o) builder & linker
├── build/                     # Compiled standalone stage binaries
├── output/                    # Generated intermediate files, target.c, program.o, program
├── doc/                       # Grammar, examples, data structures, and file format specs
└── test/                      # Sample .citu test programs
```

## Build & Run

Requires `g++` (C++17), `gcc`, and `make`.

### Using `Makefile` (Recommended)

```bash
make                              # Build all 7 compiler stages into build/
make run FILE=test/test1.citu     # Compile through all 7 stages and run ./output/program
make compile FILE=test/test1.citu # Compile through all 7 stages without executing
make cfg FILE=test/test1.citu     # Run through Stage 5 and print Basic Blocks + CFG
make verbose FILE=test/test1.citu # Run lexer + LL(1) parser in --verbose mode
make clean                        # Remove build/ and output/
```

### Running Stages Manually

```bash
./build/lexer test/test1.citu
./build/parser                    # add --verbose to print FIRST/FOLLOW, table, and trace
./build/semantic
./build/code_generator
./build/optimizer                 # add --cfg to print Basic Blocks & Control Flow Graph
./build/target_codegen
./build/linker
./output/program
```

## Documentation

All Phase 1 specification documents are located in `doc/`:
- **Grammar Specification** (`Citu_Grammar_Updated`) — lexical rules, keywords, and EBNF grammar for Citu v2.0
- **Example Programs** (`Citu_Example_Programs`) — sample `.citu` programs exercising structs, loops, conditionals, and all data types
- **Data Structures Documentation** (`data_structures`) — LL(1) transformations, C++ STL structures, scoped symbol table, struct table, and AST
- **Intermediate File Format Specification** (`intermediate_file_format`) — exact schemas for all inter-stage files and the delete-on-failure contract
