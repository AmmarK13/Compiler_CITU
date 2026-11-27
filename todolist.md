# Citu v2.0 Compiler — Project To-Do List

## Phase 1: Documentation (Revisit & Finalize)
- [x] Revisit and finalize `Citu_Grammar_Updated.tex` / `.pdf` (multi-type declarations, `banawat` structs, `meidalo` assignment, `karo`/`jiswaqttaq`/`zaidakaro`/`kamkaro`, `#` comments)
- [x] Revisit and finalize `Citu_Example_Programs.tex` (`test1.citu`–`test4.citu` covering all v2.0 features)
- [x] Revisit and finalize `data_structures.tex` (LL(1)-transformed grammar, `FIRST`/`FOLLOW`, `parsingTable`, scoped symbol table, struct table, AST)
- [x] Revisit and finalize `intermediate_file_format.tex` (pipe-safe `tokens.txt`, depth-prefixed `parse_tree.txt`, unified `symbol_table.txt` with `KIND` + slot-index `OFFSET`, offset-addressed TAC, delete-on-failure)

## Shared Foundation (`citu_common.h`)
- [x] Create `citu_common.h` with shared structs (`Token`, `ParseNode`, `SymbolEntry`, `TraceStep`), `FileIO`, and `CompilerStage` base class
- [ ] Review `citu_common.h` helper functions while integrating `parser.cpp` and downstream stages

## Stage 1: Lexical Analyzer (`lexer.cpp`)
- [x] Write and rewire OOP `lexer.cpp` using `citu_common.h` and `CompilerStage`
- [x] Verify tokenization of all Citu v2.0 features (`#` comments, `banawat`, `meidalo`, `karo`/`kamkaro`, `float`/`char`/`bool`/`string`) and delete-on-failure

## Stage 2: Syntax Analyzer (`parser.cpp`)
- [ ] Review and write `parser.cpp` wired with updated `lexer.cpp` and `citu_common.h` functions
- [ ] Review and verify the `LL1Parser` class (left-factored `ID_STMT_TAIL` and `CONDITION_TAIL`, `FIRST`/`FOLLOW`, LL(1) parsing table, depth-prefixed `parse_tree.txt` output)
- [ ] Test end-to-end `lexer -> parser` pipeline on `test1.citu`–`test4.citu` plus syntax-error and missing-input delete-on-failure cases

## Stage 3: Semantic Analyzer (`semantic.cpp`)
- [ ] Finalize architecture and OOP class design for `semantic.cpp` (reading `parse_tree.txt` via `FileIO::readParseTree`)
- [ ] Implement scoped variable tracking (global + numbered `karo_N` scopes) and `banawat` struct field/type validation
- [ ] Emit unified `symbol_table.txt` (`KIND | NAME | DATA_TYPE | SCOPE | OFFSET | LINE_NUMBER`) with 0-based slot-index offsets and delete-on-failure
- [ ] Test semantic error reporting (undeclared identifiers/structs, duplicate declarations, invalid field access, type mismatches)

## Stage 4: Intermediate Code Generator (`code_generator.cpp`)
- [ ] Design and implement `code_generator.cpp` reading `parse_tree.txt` and `symbol_table.txt` to emit offset-addressed Three-Address Code (`output/intermediate.txt`)
