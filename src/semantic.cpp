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

}

int main()
{
    return 0;
}
