#include "citu_common.h"

namespace citu {

// ---------- Dedicated Symbol Table (Scoped Variables + Struct Definitions) ----------

class SymbolTable {
public:
    void clear();

    // Scope management
    void enterScope(const string& scopeName);
    void exitScope();
    string currentScopeName() const;

    // Core symbol table operations: insert, search, update, remove
    bool insert(const SymbolEntry& entry);
    SymbolEntry* search(const string& name);
    const SymbolEntry* search(const string& name) const;
    const SymbolEntry* searchCurrentScope(const string& name) const;
    bool update(const string& name, const SymbolEntry& updated);
    bool remove(const string& name);

    // Banawat struct & field operations
    bool insertStruct(const string& structName, int line);
    bool insertField(const string& structName, const string& fieldName,
                     const string& fieldType, int offset, int line);
    bool hasStruct(const string& structName) const;
    int structDeclLine(const string& structName) const;
    bool hasField(const string& structName, const string& fieldName) const;
    string lookupFieldType(const string& structName, const string& fieldName) const;

    // Ordered entries for symbol_table.txt serialization and display
    const vector<SymbolEntry>& entries() const { return entries_; }
    void print() const;

private:
    struct ScopeFrame {
        string name;                      // "global", "karo_N", or "block_N"
        map<string, SymbolEntry> symbols; // variables declared in this scope
    };

    vector<ScopeFrame> scopeStack_;
    map<string, map<string, string>> structFields_; // structName -> { fieldName -> fieldType }
    map<string, int> structDeclLines_;              // structName -> declaration line
    vector<SymbolEntry> entries_;                   // ordered rows for symbol_table.txt
};

void SymbolTable::clear() {
    scopeStack_.clear();
    structFields_.clear();
    structDeclLines_.clear();
    entries_.clear();
}

void SymbolTable::enterScope(const string& scopeName) {
    scopeStack_.push_back({scopeName, {}});
}

void SymbolTable::exitScope() {
    if (!scopeStack_.empty()) {
        scopeStack_.pop_back();
    }
}

string SymbolTable::currentScopeName() const {
    return scopeStack_.empty() ? "" : scopeStack_.back().name;
}

bool SymbolTable::insert(const SymbolEntry& entry) {
    if (scopeStack_.empty()) return false;
    ScopeFrame& current = scopeStack_.back();
    if (current.symbols.count(entry.name) != 0) {
        return false; // Duplicate in current scope
    }
    current.symbols[entry.name] = entry;
    entries_.push_back(entry);
    return true;
}

SymbolEntry* SymbolTable::search(const string& name) {
    for (auto it = scopeStack_.rbegin(); it != scopeStack_.rend(); ++it) {
        auto found = it->symbols.find(name);
        if (found != it->symbols.end()) {
            return &found->second;
        }
    }
    return nullptr;
}

const SymbolEntry* SymbolTable::search(const string& name) const {
    for (auto it = scopeStack_.rbegin(); it != scopeStack_.rend(); ++it) {
        auto found = it->symbols.find(name);
        if (found != it->symbols.end()) {
            return &found->second;
        }
    }
    return nullptr;
}

const SymbolEntry* SymbolTable::searchCurrentScope(const string& name) const {
    if (scopeStack_.empty()) return nullptr;
    const auto& symbols = scopeStack_.back().symbols;
    auto found = symbols.find(name);
    return (found != symbols.end()) ? &found->second : nullptr;
}

bool SymbolTable::update(const string& name, const SymbolEntry& updated) {
    for (auto it = scopeStack_.rbegin(); it != scopeStack_.rend(); ++it) {
        auto found = it->symbols.find(name);
        if (found != it->symbols.end()) {
            string targetScope = it->name;
            found->second = updated;
            for (SymbolEntry& e : entries_) {
                if (e.kind == "var" && e.name == name && e.scope == targetScope) {
                    e = updated;
                    break;
                }
            }
            return true;
        }
    }
    return false;
}

bool SymbolTable::remove(const string& name) {
    if (scopeStack_.empty()) return false;
    ScopeFrame& current = scopeStack_.back();
    if (current.symbols.erase(name) == 0) {
        return false;
    }
    for (auto it = entries_.begin(); it != entries_.end(); ++it) {
        if (it->kind == "var" && it->name == name && it->scope == current.name) {
            entries_.erase(it);
            break;
        }
    }
    return true;
}

bool SymbolTable::insertStruct(const string& structName, int line) {
    if (structFields_.count(structName) != 0) return false;
    structFields_[structName] = {};
    structDeclLines_[structName] = line;
    entries_.push_back({"struct", structName, "struct", "global", -1, line});
    return true;
}

bool SymbolTable::insertField(const string& structName, const string& fieldName,
                              const string& fieldType, int offset, int line) {
    auto structIt = structFields_.find(structName);
    if (structIt == structFields_.end()) return false;
    if (structIt->second.count(fieldName) != 0) return false;

    structIt->second[fieldName] = fieldType;
    entries_.push_back({"field", fieldName, fieldType, structName, offset, line});
    return true;
}

bool SymbolTable::hasStruct(const string& structName) const {
    return structFields_.count(structName) != 0;
}

int SymbolTable::structDeclLine(const string& structName) const {
    auto it = structDeclLines_.find(structName);
    return (it != structDeclLines_.end()) ? it->second : 0;
}

bool SymbolTable::hasField(const string& structName, const string& fieldName) const {
    auto structIt = structFields_.find(structName);
    if (structIt == structFields_.end()) return false;
    return structIt->second.count(fieldName) != 0;
}

string SymbolTable::lookupFieldType(const string& structName, const string& fieldName) const {
    auto structIt = structFields_.find(structName);
    if (structIt == structFields_.end()) return "";
    auto fieldIt = structIt->second.find(fieldName);
    return (fieldIt != structIt->second.end()) ? fieldIt->second : "";
}

void SymbolTable::print() const {
    cout << "SYMBOL TABLE\n";
    cout << "KIND | NAME | DATA_TYPE | SCOPE | OFFSET | LINE_NUMBER\n";
    for (const SymbolEntry& e : entries_) {
        cout << e.kind << " | " << e.name << " | " << e.dataType << " | "
             << e.scope << " | " << (e.offset >= 0 ? to_string(e.offset) : "-")
             << " | " << e.line << "\n";
    }
}
class SemanticAnalyzer : public CompilerStage {
public:
    SemanticAnalyzer() : CompilerStage("Semantic") {}

    bool analyze(const ParseNode* root);
    bool run(const string& treePath  = "output/parse_tree.txt",
             const string& tablePath = "output/symbol_table.txt");

    const vector<SymbolEntry>& entries() const { return symTable_.entries(); }
    void printSymbolTable() const { symTable_.print(); }

private:
    SymbolTable symTable_;
    int karoCounter_  = 0;
    int blockCounter_ = 0;

    // --- Declaration & type-rule utilities ---
    void declareVar(const string& name, const string& type, int line);

    static bool isBuiltinType(const string& type);
    static bool isNumeric(const string& type);
    bool isValidType(const string& type) const;
    static bool isAssignable(const string& targetType, const string& valueType);
    static string resultType(const string& lhsType, const string& op, const string& rhsType);

    // --- Statement & declaration analyzers ---
    void analyzeNode(const ParseNode* node);
    void analyzeBlock(const ParseNode* blockNode);
    void analyzeStructDef(const ParseNode* node);
    void analyzeBuiltinDecl(const ParseNode* node);
    void analyzeIdStatement(const ParseNode* idNode, const ParseNode* tailNode);
    void analyzeInput(const ParseNode* node);
    void analyzeOutput(const ParseNode* node);
    void analyzeIf(const ParseNode* node);
    void analyzeWhile(const ParseNode* node);
    void analyzeFor(const ParseNode* node);

    // --- Expression, condition & variable type checkers ---
    void checkCondition(const ParseNode* condNode);
    void checkRelational(const string& lhsType, const string& op,
                         const string& rhsType, int line);
    string evaluateExpression(const ParseNode* exprNode);
    string evaluateTerm(const ParseNode* termNode);
    string evaluateFactor(const ParseNode* factorNode);
    string resolveVariableNode(const ParseNode* varNode);
    string resolveVariableChain(const Token& baseTok, const ParseNode* varTail);

    // --- Parse-tree extraction helpers ---
    static string extractDataType(const ParseNode* dataTypeNode);
    static void collectIdentifiers(const ParseNode* idListNode, vector<Token>& out);
    static void collectIdentifierTail(const ParseNode* tailNode, vector<Token>& out);
    static int firstLeafLine(const ParseNode* node);
};
void SemanticAnalyzer::declareVar(const string& name, const string& type, int line) {
    // Prevent duplicate declarations in the same scope or collisions with struct names.
    if (const SymbolEntry* dup = symTable_.searchCurrentScope(name)) {
        reportError(line, "duplicate declaration of '" + name + "' in scope '" +
                          symTable_.currentScopeName() + "' (first declared at line " +
                          to_string(dup->line) + ")");
        return;
    }
    if (symTable_.hasStruct(name)) {
        reportError(line, "variable '" + name + "' conflicts with banawat struct type '" + name + "'");
        return;
    }

    SymbolEntry entry{"var", name, type, symTable_.currentScopeName(), -1, line};
    symTable_.insert(entry);
}

bool SemanticAnalyzer::isBuiltinType(const string& type) {
    return type == "int" || type == "float" || type == "bool" ||
           type == "char" || type == "string";
}

bool SemanticAnalyzer::isNumeric(const string& type) {
    return type == "int" || type == "float";
}

bool SemanticAnalyzer::isValidType(const string& type) const {
    return isBuiltinType(type) || symTable_.hasStruct(type);
}

bool SemanticAnalyzer::isAssignable(const string& targetType, const string& valueType) {
    if (targetType == "error" || valueType == "error") return true; // avoid cascading errors
    if (targetType == valueType) return true;
    if (targetType == "float" && valueType == "int") return true;   // safe int -> float widening
    return false;
}

// Type-checking and promotion rule for binary operators.
// Returns the resulting type ("int", "float", "bool"), "error" if an operand already
// failed, or "" (empty string) if the operand types are incompatible with `op`.
string SemanticAnalyzer::resultType(const string& lhsType, const string& op, const string& rhsType) {
    if (lhsType == "error" || rhsType == "error") {
        return "error";
    }

    if (op == "+" || op == "-" || op == "*" || op == "/") {
        if (!isNumeric(lhsType) || !isNumeric(rhsType)) return "";
        return (lhsType == "float" || rhsType == "float") ? "float" : "int";
    }

    if (op == "%") {
        if (lhsType == "int" && rhsType == "int") return "int";
        return "";
    }

    if (op == "==" || op == "!=") {
        bool ok = (lhsType == rhsType && isBuiltinType(lhsType)) ||
                  (isNumeric(lhsType) && isNumeric(rhsType));
        return ok ? "bool" : "";
    }

    if (op == "<" || op == ">" || op == "<=" || op == ">=") {
        if (isNumeric(lhsType) && isNumeric(rhsType)) return "bool";
        return "";
    }

    return "";
}

// ---------- Parse-Tree Extraction Helpers ----------

string SemanticAnalyzer::extractDataType(const ParseNode* dataTypeNode) {
    // DATA_TYPE -> BUILTIN_TYPE -> leaf, or DATA_TYPE -> IDENTIFIER leaf
    const ParseNode* child = dataTypeNode->children[0].get();
    if (child->label == "BUILTIN_TYPE") return child->children[0]->token.value;
    return child->token.value;
}

void SemanticAnalyzer::collectIdentifiers(const ParseNode* idListNode, vector<Token>& out) {
    // IDENTIFIER_LIST -> IDENTIFIER IDENTIFIER_LIST_TAIL
    out.push_back(idListNode->children[0]->token);
    collectIdentifierTail(idListNode->children[1].get(), out);
}

void SemanticAnalyzer::collectIdentifierTail(const ParseNode* tailNode, vector<Token>& out) {
    // IDENTIFIER_LIST_TAIL -> , IDENTIFIER IDENTIFIER_LIST_TAIL | EPSILON
    while (tailNode && tailNode->children.size() == 3) {
        out.push_back(tailNode->children[1]->token);
        tailNode = tailNode->children[2].get();
    }
}

int SemanticAnalyzer::firstLeafLine(const ParseNode* node) {
    if (!node) return 0;
    if (node->isLeaf) return node->token.line;
    for (const auto& child : node->children) {
        int line = firstLeafLine(child.get());
        if (line > 0) return line;
    }
    return 0;
}

// ---------- Statement & Declaration Analyzers ----------

void SemanticAnalyzer::analyzeNode(const ParseNode* node) {
    if (!node || node->isLeaf) return;

    const string& lbl = node->label;
    if (lbl == "EPSILON") return;

    if (lbl == "BLOCK")            { analyzeBlock(node); return; }
    if (lbl == "STRUCT_DEF")       { analyzeStructDef(node); return; }
    if (lbl == "BUILTIN_DECL")     { analyzeBuiltinDecl(node); return; }
    if (lbl == "INPUT_STATEMENT")  { analyzeInput(node); return; }
    if (lbl == "OUTPUT_STATEMENT") { analyzeOutput(node); return; }
    if (lbl == "IF_STATEMENT")     { analyzeIf(node); return; }
    if (lbl == "WHILE_STATEMENT")  { analyzeWhile(node); return; }
    if (lbl == "FOR_STATEMENT")    { analyzeFor(node); return; }

    // Left-factored STATEMENT -> IDENTIFIER ID_STMT_TAIL
    if (lbl == "STATEMENT" && node->children.size() == 2 &&
        node->children[1]->label == "ID_STMT_TAIL") {
        analyzeIdStatement(node->children[0].get(), node->children[1].get());
        return;
    }

    for (const auto& child : node->children) {
        analyzeNode(child.get());
    }
}

void SemanticAnalyzer::analyzeBlock(const ParseNode* blockNode) {
    // BLOCK -> { STATEMENT_LIST }
    symTable_.enterScope("block_" + to_string(++blockCounter_));
    for (const auto& child : blockNode->children) {
        analyzeNode(child.get());
    }
    symTable_.exitScope();
}

void SemanticAnalyzer::analyzeStructDef(const ParseNode* node) {
    // STRUCT_DEF -> banawat IDENTIFIER { FIELD_LIST }
    const Token& nameTok = node->children[1]->token;
    const string& structName = nameTok.value;

    if (symTable_.hasStruct(structName)) {
        reportError(nameTok.line, "duplicate banawat struct '" + structName +
                                  "' (first defined at line " +
                                  to_string(symTable_.structDeclLine(structName)) + ")");
        return;
    }
    if (symTable_.search(structName) != nullptr) {
        reportError(nameTok.line, "banawat struct '" + structName +
                                  "' conflicts with an existing variable");
        return;
    }

    symTable_.insertStruct(structName, nameTok.line);

    // Walk FIELD_LIST -> FIELD_DECL FIELD_LIST_TAIL and assign 0-based slot offsets.
    int slotOffset = 0;
    const ParseNode* listNode = node->children[3].get();
    while (listNode && listNode->children.size() == 2) {
        const ParseNode* fieldDecl = listNode->children[0].get();
        // FIELD_DECL -> DATA_TYPE IDENTIFIER_LIST ;
        string fieldType = extractDataType(fieldDecl->children[0].get());
        int typeLine = firstLeafLine(fieldDecl->children[0].get());

        if (fieldType == structName) {
            reportError(typeLine, "banawat struct '" + structName + "' cannot contain itself");
        } else if (!isValidType(fieldType)) {
            reportError(typeLine, "unknown field type '" + fieldType + "' in struct '" + structName + "'");
        }

        vector<Token> fieldNames;
        collectIdentifiers(fieldDecl->children[1].get(), fieldNames);
        for (const Token& fTok : fieldNames) {
            if (!symTable_.insertField(structName, fTok.value, fieldType, slotOffset, fTok.line)) {
                reportError(fTok.line, "duplicate field '" + fTok.value +
                                       "' in banawat struct '" + structName + "'");
                continue;
            }
            ++slotOffset;
        }

        listNode = listNode->children[1].get(); // FIELD_LIST_TAIL
    }
}

void SemanticAnalyzer::analyzeBuiltinDecl(const ParseNode* node) {
    // BUILTIN_DECL -> BUILTIN_TYPE IDENTIFIER_LIST ;
    string type = node->children[0]->children[0]->token.value;
    vector<Token> names;
    collectIdentifiers(node->children[1].get(), names);
    for (const Token& tok : names) {
        declareVar(tok.value, type, tok.line);
    }
}

void SemanticAnalyzer::analyzeIdStatement(const ParseNode* idNode, const ParseNode* tailNode) {
    const Token& firstTok = idNode->token;

    // Case 1: Custom struct variable declaration:
    //   ID_STMT_TAIL -> IDENTIFIER IDENTIFIER_LIST_TAIL ;
    if (tailNode->children[0]->isLeaf && tailNode->children[0]->token.type == "IDENTIFIER") {
        const string& typeName = firstTok.value;
        bool knownStruct = symTable_.hasStruct(typeName);
        if (!knownStruct) {
            reportError(firstTok.line, "unknown banawat struct type '" + typeName + "'");
        }

        vector<Token> varNames;
        varNames.push_back(tailNode->children[0]->token);
        collectIdentifierTail(tailNode->children[1].get(), varNames);
        for (const Token& vTok : varNames) {
            declareVar(vTok.value, knownStruct ? typeName : "error", vTok.line);
        }
        return;
    }

    // Case 2: Assignment statement:
    //   ID_STMT_TAIL -> VARIABLE_TAIL meidalo EXPRESSION ;
    string lhsType = resolveVariableChain(firstTok, tailNode->children[0].get());
    string rhsType = evaluateExpression(tailNode->children[2].get());

    if (!isAssignable(lhsType, rhsType)) {
        reportError(firstTok.line, "type mismatch in assignment: cannot assign '" +
                                   rhsType + "' to '" + lhsType + "'");
    }
}

void SemanticAnalyzer::analyzeInput(const ParseNode* node) {
    // INPUT_STATEMENT -> padho ( VARIABLE ) ;
    const ParseNode* varNode = node->children[2].get();
    string varType = resolveVariableNode(varNode);
    if (varType != "error" && !isBuiltinType(varType)) {
        reportError(firstLeafLine(varNode),
                    "padho() cannot read directly into struct type '" + varType +
                    "'; read into a specific field instead");
    }
}

void SemanticAnalyzer::analyzeOutput(const ParseNode* node) {
    // OUTPUT_STATEMENT -> likho ( EXPRESSION ) ;
    const ParseNode* exprNode = node->children[2].get();
    string exprType = evaluateExpression(exprNode);
    if (exprType != "error" && !isBuiltinType(exprType)) {
        reportError(firstLeafLine(exprNode),
                    "likho() cannot print whole struct type '" + exprType +
                    "'; print a specific field instead");
    }
}

void SemanticAnalyzer::analyzeIf(const ParseNode* node) {
    // IF_STATEMENT -> agar ( CONDITION ) BLOCK ELSE_PART
    checkCondition(node->children[2].get());
    analyzeBlock(node->children[4].get()); // then-block gets its own block_N scope
    analyzeNode(node->children[5].get());  // optional warna BLOCK gets its own block_M scope
}

void SemanticAnalyzer::analyzeWhile(const ParseNode* node) {
    // WHILE_STATEMENT -> jabtak ( CONDITION ) BLOCK
    checkCondition(node->children[2].get());
    analyzeBlock(node->children[4].get()); // loop body gets its own block_N scope
}

void SemanticAnalyzer::analyzeFor(const ParseNode* node) {
    // FOR_STATEMENT -> karo ( FOR_INIT ; jiswaqttaq FOR_CONDITION ; FOR_UPDATE ) BLOCK
    symTable_.enterScope("karo_" + to_string(++karoCounter_));

    // FOR_INIT -> DATA_TYPE IDENTIFIER meidalo EXPRESSION
    const ParseNode* initNode = node->children[2].get();
    string loopType = extractDataType(initNode->children[0].get());
    const Token& loopVar = initNode->children[1]->token;
    string initExprType = evaluateExpression(initNode->children[3].get());

    if (!isNumeric(loopType)) {
        reportError(loopVar.line, "karo loop variable '" + loopVar.value +
                                  "' must be numeric (int or float), got '" + loopType + "'");
    }
    if (!isAssignable(loopType, initExprType)) {
        reportError(loopVar.line, "cannot initialize '" + loopType + "' loop variable '" +
                                  loopVar.value + "' with '" + initExprType + "'");
    }
    declareVar(loopVar.value, isValidType(loopType) ? loopType : "error", loopVar.line);

    // FOR_CONDITION -> IDENTIFIER RELATIONAL_OPERATOR EXPRESSION
    const ParseNode* condNode = node->children[5].get();
    const Token& condVarTok = condNode->children[0]->token;
    const SymbolEntry* sym = symTable_.search(condVarTok.value);
    string lhsType = "error";
    if (!sym) {
        reportError(condVarTok.line, "use of undeclared variable '" + condVarTok.value + "'");
    } else {
        lhsType = sym->dataType;
    }
    string op = condNode->children[1]->children[0]->token.value;
    string rhsType = evaluateExpression(condNode->children[2].get());
    checkRelational(lhsType, op, rhsType, condVarTok.line);

    // Analyze loop body statements directly inside the karo_N scope (so redeclaring
    // the loop variable in the body is caught as a duplicate), then exit karo_N.
    const ParseNode* bodyBlock = node->children[9].get();
    for (const auto& child : bodyBlock->children) {
        analyzeNode(child.get());
    }
    symTable_.exitScope();
}

// ---------- Expression, Condition & Variable Type Checkers ----------

void SemanticAnalyzer::checkCondition(const ParseNode* condNode) {
    // CONDITION -> EXPRESSION CONDITION_TAIL
    const ParseNode* exprNode = condNode->children[0].get();
    const ParseNode* tailNode = condNode->children[1].get();
    string lhsType = evaluateExpression(exprNode);
    int line = firstLeafLine(exprNode);

    // Bare boolean condition (e.g., agar (s.passed) or agar (true))
    if (tailNode->children.size() == 1 && tailNode->children[0]->label == "EPSILON") {
        if (lhsType != "error" && lhsType != "bool") {
            reportError(line, "condition must be a relational expression or 'bool', got '" +
                              lhsType + "'");
        }
        return;
    }

    // CONDITION_TAIL -> RELATIONAL_OPERATOR EXPRESSION
    string op = tailNode->children[0]->children[0]->token.value;
    string rhsType = evaluateExpression(tailNode->children[1].get());
    checkRelational(lhsType, op, rhsType, line);
}

void SemanticAnalyzer::checkRelational(const string& lhsType, const string& op,
                                       const string& rhsType, int line) {
    string res = resultType(lhsType, op, rhsType);
    if (!res.empty()) return;

    if (op == "==" || op == "!=") {
        reportError(line, "cannot compare '" + lhsType + "' and '" + rhsType + "' with '" + op + "'");
    } else {
        reportError(line, "relational operator '" + op +
                          "' requires numeric operands, got '" + lhsType + "' and '" + rhsType + "'");
    }
}

string SemanticAnalyzer::evaluateExpression(const ParseNode* exprNode) {
    // EXPRESSION -> TERM EXPRESSION_TAIL
    string leftType = evaluateTerm(exprNode->children[0].get());
    const ParseNode* tail = exprNode->children[1].get();

    while (tail && tail->children.size() == 3) {
        const Token& opTok = tail->children[0]->token;
        string rightType = evaluateTerm(tail->children[1].get());

        string res = resultType(leftType, opTok.value, rightType);
        if (res.empty()) {
            reportError(opTok.line, "operator '" + opTok.value +
                                    "' requires numeric operands, got '" +
                                    leftType + "' and '" + rightType + "'");
            leftType = "error";
        } else {
            leftType = res;
        }
        tail = tail->children[2].get();
    }
    return leftType;
}

string SemanticAnalyzer::evaluateTerm(const ParseNode* termNode) {
    // TERM -> FACTOR TERM_TAIL
    string leftType = evaluateFactor(termNode->children[0].get());
    const ParseNode* tail = termNode->children[1].get();

    while (tail && tail->children.size() == 3) {
        const Token& opTok = tail->children[0]->token;
        string rightType = evaluateFactor(tail->children[1].get());

        string res = resultType(leftType, opTok.value, rightType);
        if (res.empty()) {
            if (opTok.value == "%") {
                reportError(opTok.line, "operator '%' requires 'int' operands, got '" +
                                        leftType + "' and '" + rightType + "'");
            } else {
                reportError(opTok.line, "operator '" + opTok.value +
                                        "' requires numeric operands, got '" +
                                        leftType + "' and '" + rightType + "'");
            }
            leftType = "error";
        } else {
            leftType = res;
        }
        tail = tail->children[2].get();
    }
    return leftType;
}

string SemanticAnalyzer::evaluateFactor(const ParseNode* factorNode) {
    // FACTOR -> VARIABLE | literal | ( EXPRESSION )
    if (factorNode->children.size() == 3) {
        return evaluateExpression(factorNode->children[1].get());
    }

    const ParseNode* child = factorNode->children[0].get();
    if (child->label == "VARIABLE") return resolveVariableNode(child);

    const string& t = child->token.type;
    if (t == "INT_LITERAL")    return "int";
    if (t == "FLOAT_LITERAL")  return "float";
    if (t == "BOOL_LITERAL")   return "bool";
    if (t == "CHAR_LITERAL")   return "char";
    if (t == "STRING_LITERAL") return "string";
    return "error";
}

string SemanticAnalyzer::resolveVariableNode(const ParseNode* varNode) {
    // VARIABLE -> IDENTIFIER VARIABLE_TAIL
    return resolveVariableChain(varNode->children[0]->token, varNode->children[1].get());
}

string SemanticAnalyzer::resolveVariableChain(const Token& baseTok, const ParseNode* varTail) {
    const SymbolEntry* sym = symTable_.search(baseTok.value);
    if (!sym) {
        reportError(baseTok.line, "use of undeclared variable '" + baseTok.value + "'");
        return "error";
    }

    string currentType = sym->dataType;
    const ParseNode* tail = varTail;

    // Walk zero or more ". IDENTIFIER" member accesses (supports nested structs too).
    while (tail && tail->children.size() == 3) {
        const Token& fieldTok = tail->children[1]->token;
        if (!symTable_.hasStruct(currentType)) {
            reportError(fieldTok.line, "cannot access field '" + fieldTok.value +
                                       "' on non-struct type '" + currentType + "'");
            return "error";
        }

        string fieldType = symTable_.lookupFieldType(currentType, fieldTok.value);
        if (fieldType.empty()) {
            reportError(fieldTok.line, "banawat struct '" + currentType +
                                       "' has no field named '" + fieldTok.value + "'");
            return "error";
        }

        currentType = fieldType;
        tail = tail->children[2].get();
    }
    return currentType;
}

// ---------- Public Entry Points ----------

bool SemanticAnalyzer::analyze(const ParseNode* root) {
    resetErrors();
    symTable_.clear();
    karoCounter_  = 0;
    blockCounter_ = 0;

    symTable_.enterScope("global");
    analyzeNode(root);
    symTable_.exitScope();

    return !hasErrors();
}

bool SemanticAnalyzer::run(const string& treePath, const string& tablePath) {
    auto root = FileIO::readParseTree(treePath);
    if (!root) {
        reportError(0, "could not read '" + treePath + "' (run the parser first)");
        return failAndClean(tablePath);
    }

    if (!analyze(root.get())) {
        return failAndClean(tablePath, "Semantic analysis failed. " + tablePath + " was not generated.");
    }

    if (!FileIO::writeSymbolTable(tablePath, symTable_.entries())) {
        reportError(0, "could not write '" + tablePath + "'");
        return failAndClean(tablePath);
    }

    symTable_.print();
    cout << "\nSemantic analysis passed. Symbol table written to " << tablePath << "\n";
    return true;
}

}
int main(int argc, char* argv[]) {
    string treePath  = (argc >= 2) ? argv[1] : "output/parse_tree.txt";
    string tablePath = (argc >= 3) ? argv[2] : "output/symbol_table.txt";

    citu::SemanticAnalyzer analyzer;
    return analyzer.run(treePath, tablePath) ? 0 : 1;
}