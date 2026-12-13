# Citu v2.0 Compiler — Project To-Do List

## Phase 1: Documentation (Revisit & Finalize)
- [x] Revisit and finalize `Citu_Grammar_Updated.tex` / `.pdf` (multi-type declarations, `banawat` structs, `meidalo` assignment, `karo`/`jiswaqttaq`/`zaidakaro`/`kamkaro`, `#` comments)
- [x] Revisit and finalize `Citu_Example_Programs.tex` (`test1.citu`–`test4.citu` covering all v2.0 features)
- [x] Revisit and finalize `data_structures.tex` (LL(1)-transformed grammar, `FIRST`/`FOLLOW`, `parsingTable`, scoped symbol table, struct table, AST)
- [x] Revisit and finalize `intermediate_file_format.tex` (pipe-safe `tokens.txt`, depth-prefixed `parse_tree.txt`, unified `symbol_table.txt` with `KIND` + slot-index `OFFSET`, offset-addressed TAC, delete-on-failure)

## Shared Foundation (`citu_common.h`)
- [x] Create `citu_common.h` with shared structs (`Token`, `ParseNode`, `SymbolEntry`, `TraceStep`), `FileIO`, and `CompilerStage` base class
- [x] Integrate `citu_common.h` across all 7 compiler stages

## Stage 1: Lexical Analyzer (`lexer.cpp`)
- [x] Write and rewire OOP `lexer.cpp` using `citu_common.h` and `CompilerStage`
- [x] Verify tokenization of all Citu v2.0 features (`#` comments, `banawat`, `meidalo`, `karo`/`kamkaro`, `float`/`char`/`bool`/`string`) and delete-on-failure

## Stage 2: Syntax Analyzer (`parser.cpp`)
- [x] Write OOP `parser.cpp` wired with `lexer.cpp` and `citu_common.h`
- [x] Implement `LL1Parser` class (`isTerminal()`, explicit `computeFirstAndNullable()`, left-factored `ID_STMT_TAIL` and `CONDITION_TAIL`, zero-conflict LL(1) table, `--verbose`, depth-prefixed `parse_tree.txt`)
- [x] Verify end-to-end `lexer -> parser` pipeline and delete-on-failure behavior

## Stage 3: Semantic Analyzer (`semantic.cpp`)
- [x] Design and implement OOP `SemanticAnalyzer` reading `parse_tree.txt` via `FileIO::readParseTree`
- [x] Implement dedicated `SymbolTable` class (`insert`, `search`, `searchCurrentScope`, `update`, `remove`, `enterScope`, `exitScope`) and explicit `resultType()` helper
- [x] Support `global`, `karo_N`, and `block_N` (`agar`/`warna`/`jabtak`) scopes plus `banawat` struct field/type validation
- [x] Emit unified `symbol_table.txt` (`KIND | NAME | DATA_TYPE | SCOPE | OFFSET | LINE_NUMBER`) with 0-based slot-index offsets and delete-on-failure
- [x] Verify semantic error reporting (undeclared identifiers/structs, out-of-scope block variables, duplicate declarations, invalid field access, type mismatches)

## Stage 4: Intermediate Code Generator (`code_generator.cpp`)
- [x] Implement OOP `CodeGenerator` reading `parse_tree.txt` and `symbol_table.txt`
- [x] Emit linear Three-Address Code (`vector<string>`) with `IF_FALSE` branching and scope-aware slot-index struct offsets to `output/intermediate.txt`

## Stage 5: Machine-Independent Code Optimizer (`optimizer.cpp`)
- [x] Implement Basic Block partitioning (Leader Rules) and Control Flow Graph construction (`--cfg`)
- [x] Implement fixed-point optimization loop: Constant Folding, Constant Propagation, Copy Propagation, Algebraic Simplification & TAC-only Strength Reduction, Common Subexpression Elimination (CSE), and CFG Unreachable + Live-Variable Dead Code Elimination
- [x] Emit optimized TAC to `output/optimized.txt` with delete-on-failure

## Stage 6: Target Code Generator (`target_codegen.cpp`)
- [x] Implement OOP `TargetCodeGenerator` reading `output/optimized.txt` and `output/symbol_table.txt`
- [x] Infer temporary types, emit C `typedef struct` definitions for `banawat` types, and lower TAC 1-to-1 to flat C11 (`output/target.c`)

## Stage 7: Object Generator & Linker (`linker.cpp`)
- [x] Implement standalone `Linker` compiling `output/target.c` to `output/program.o` and linking into native executable `output/program` via `gcc`
- [x] Verify end-to-end compilation and execution of compiled Citu v2.0 binaries

## Build System & Final Polish
- [x] Create `Makefile` (`all`, `compile`, `run`, `cfg`, `verbose`, `clean`, `clean-output`)
- [ ] Run full `make run` verification across all local `test1.citu`–`test4.citu` files
- [ ] Update `README.md` with the final 7-stage pipeline and `Makefile` commands
