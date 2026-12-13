
#include "citu_common.h"

namespace citu {

class CodeGenerator : public CompilerStage {
public:
    CodeGenerator() : CompilerStage("CodeGen") {}

    bool generate(const ParseNode* root, const vector<SymbolEntry>& symbols);
    bool run(const string& treePath  = "output/parse_tree.txt",
             const string& tablePath = "output/symbol_table.txt",
             const string& outPath   = "output/intermediate.txt");

    const vector<string>& instructions() const { return code_; }
    void printCode() const;

private:
    struct FieldInfo {
        string type;
        int offset = 0;
    };

    vector<string> code_;                                   // linear TAC instructions
    map<string, map<string, string>> scopeVars_;            // scope -> { varName -> dataType }
    map<string, map<string, FieldInfo>> structFields_;      // structName -> { fieldName -> {type, offset} }
    vector<string> scopeStack_;                             // mirrors semantic analyzer scopes
    int tempCounter_  = 0;
    int labelCounter_ = 0;
    int karoCounter_  = 0;
    int blockCounter_ = 0;

    // --- Helper utilities ---
    string newTemp();
    string newLabel();
    void emit(const string& instr);
    void loadSymbolTable(const vector<SymbolEntry>& symbols);
    string lookupVarType(const string& varName) const;

    // --- Statement generators ---
    void genNode(const ParseNode* node);
    void genBlock(const ParseNode* blockNode);
    void genIdStatement(const ParseNode* idNode, const ParseNode* tailNode);
    void genInput(const ParseNode* node);
    void genOutput(const ParseNode* node);
    void genIf(const ParseNode* node);
    void genWhile(const ParseNode* node);
    void genFor(const ParseNode* node);

    // --- Expression, condition & variable generators ---
    string genCondition(const ParseNode* condNode);
    string genExpression(const ParseNode* exprNode);
    string genTerm(const ParseNode* termNode);
    string genFactor(const ParseNode* factorNode);
    string genVariableRead(const ParseNode* varNode);
    string genVariableTarget(const ParseNode* varNode);
    string genChainRead(const Token& baseTok, const ParseNode* varTail);
    string genChainTarget(const Token& baseTok, const ParseNode* varTail);

    // --- File output ---
    static bool writeCode(const string& path, const vector<string>& lines);
};
// ---------- Helper Utilities ----------

string CodeGenerator::newTemp() {
    return "t" + to_string(++tempCounter_);
}

string CodeGenerator::newLabel() {
    return "L" + to_string(++labelCounter_);
}

void CodeGenerator::emit(const string& instr) {
    code_.push_back(instr);
}

void CodeGenerator::loadSymbolTable(const vector<SymbolEntry>& symbols) {
    scopeVars_.clear();
    structFields_.clear();

    for (const SymbolEntry& e : symbols) {
        if (e.kind == "var") {
            scopeVars_[e.scope][e.name] = e.dataType;
        } else if (e.kind == "field") {
            structFields_[e.scope][e.name] = {e.dataType, e.offset};
        }
    }
}

string CodeGenerator::lookupVarType(const string& varName) const {
    for (auto it = scopeStack_.rbegin(); it != scopeStack_.rend(); ++it) {
        auto scopeIt = scopeVars_.find(*it);
        if (scopeIt != scopeVars_.end()) {
            auto varIt = scopeIt->second.find(varName);
            if (varIt != scopeIt->second.end()) {
                return varIt->second;
            }
        }
    }
    return "";
}

// ---------- Statement Generators ----------

void CodeGenerator::genNode(const ParseNode* node) {
    if (!node || node->isLeaf) return;

    const string& lbl = node->label;
    if (lbl == "EPSILON" || lbl == "STRUCT_DEF" || lbl == "BUILTIN_DECL") {
        return; // Declarations emit no executable TAC
    }

    if (lbl == "BLOCK")            { genBlock(node); return; }
    if (lbl == "INPUT_STATEMENT")  { genInput(node); return; }
    if (lbl == "OUTPUT_STATEMENT") { genOutput(node); return; }
    if (lbl == "IF_STATEMENT")     { genIf(node); return; }
    if (lbl == "WHILE_STATEMENT")  { genWhile(node); return; }
    if (lbl == "FOR_STATEMENT")    { genFor(node); return; }

    // Left-factored STATEMENT -> IDENTIFIER ID_STMT_TAIL
    if (lbl == "STATEMENT" && node->children.size() == 2 &&
        node->children[1]->label == "ID_STMT_TAIL") {
        genIdStatement(node->children[0].get(), node->children[1].get());
        return;
    }

    for (const auto& child : node->children) {
        genNode(child.get());
    }
}

void CodeGenerator::genBlock(const ParseNode* blockNode) {
    // BLOCK -> { STATEMENT_LIST }
    scopeStack_.push_back("block_" + to_string(++blockCounter_));
    for (const auto& child : blockNode->children) {
        genNode(child.get());
    }
    scopeStack_.pop_back();
}

void CodeGenerator::genIdStatement(const ParseNode* idNode, const ParseNode* tailNode) {
    // Case 1: Custom struct variable declaration (ID_STMT_TAIL -> IDENTIFIER ...)
    if (tailNode->children[0]->isLeaf && tailNode->children[0]->token.type == "IDENTIFIER") {
        return; // Declarations emit no executable TAC
    }

    // Case 2: Assignment (ID_STMT_TAIL -> VARIABLE_TAIL meidalo EXPRESSION ;)
    string lhs = genChainTarget(idNode->token, tailNode->children[0].get());
    string rhs = genExpression(tailNode->children[2].get());
    emit(lhs + " = " + rhs);
}

void CodeGenerator::genInput(const ParseNode* node) {
    // INPUT_STATEMENT -> padho ( VARIABLE ) ;
    string target = genVariableTarget(node->children[2].get());
    emit("READ " + target);
}

void CodeGenerator::genOutput(const ParseNode* node) {
    // OUTPUT_STATEMENT -> likho ( EXPRESSION ) ;
    string val = genExpression(node->children[2].get());
    emit("PRINT " + val);
}

void CodeGenerator::genIf(const ParseNode* node) {
    // IF_STATEMENT -> agar ( CONDITION ) BLOCK ELSE_PART
    string condVal = genCondition(node->children[2].get());
    const ParseNode* thenBlock = node->children[4].get();
    const ParseNode* elsePart  = node->children[5].get();

    bool hasElse = (elsePart->children.size() == 2); // ELSE_PART -> warna BLOCK

    if (!hasElse) {
        string endLabel = newLabel();
        emit("IF_FALSE " + condVal + " GOTO " + endLabel);
        genBlock(thenBlock);
        emit("LABEL " + endLabel);
    } else {
        string elseLabel = newLabel();
        string endLabel  = newLabel();
        emit("IF_FALSE " + condVal + " GOTO " + elseLabel);
        genBlock(thenBlock);
        emit("GOTO " + endLabel);
        emit("LABEL " + elseLabel);
        genBlock(elsePart->children[1].get());
        emit("LABEL " + endLabel);
    }
}

void CodeGenerator::genWhile(const ParseNode* node) {
    // WHILE_STATEMENT -> jabtak ( CONDITION ) BLOCK
    string startLabel = newLabel();
    string endLabel   = newLabel();

    emit("LABEL " + startLabel);
    string condVal = genCondition(node->children[2].get());
    emit("IF_FALSE " + condVal + " GOTO " + endLabel);
    genBlock(node->children[4].get());
    emit("GOTO " + startLabel);
    emit("LABEL " + endLabel);
}

void CodeGenerator::genFor(const ParseNode* node) {
    // FOR_STATEMENT -> karo ( FOR_INIT ; jiswaqttaq FOR_CONDITION ; FOR_UPDATE ) BLOCK
    scopeStack_.push_back("karo_" + to_string(++karoCounter_));

    // FOR_INIT -> DATA_TYPE IDENTIFIER meidalo EXPRESSION
    const ParseNode* initNode = node->children[2].get();
    string loopVar = initNode->children[1]->token.value;
    string initVal = genExpression(initNode->children[3].get());
    emit(loopVar + " = " + initVal);

    string startLabel = newLabel();
    string endLabel   = newLabel();
    emit("LABEL " + startLabel);

    // FOR_CONDITION -> IDENTIFIER RELATIONAL_OPERATOR EXPRESSION
    const ParseNode* condNode = node->children[5].get();
    string condVar  = condNode->children[0]->token.value;
    string op       = condNode->children[1]->children[0]->token.value;
    string rhs      = genExpression(condNode->children[2].get());
    string condTemp = newTemp();
    emit(condTemp + " = " + condVar + " " + op + " " + rhs);
    emit("IF_FALSE " + condTemp + " GOTO " + endLabel);

    // Loop body executes directly inside karo_N scope (matches semantic analyzer)
    const ParseNode* bodyBlock = node->children[9].get();
    for (const auto& child : bodyBlock->children) {
        genNode(child.get());
    }

    // FOR_UPDATE -> zaidakaro | kamkaro
    string updateKw = node->children[7]->children[0]->token.value;
    string stepOp   = (updateKw == "zaidakaro") ? "+" : "-";
    string stepTemp = newTemp();
    emit(stepTemp + " = " + loopVar + " " + stepOp + " 1");
    emit(loopVar + " = " + stepTemp);

    emit("GOTO " + startLabel);
    emit("LABEL " + endLabel);

    scopeStack_.pop_back();
}

// ---------- Expression, Condition & Variable Generators ----------

string CodeGenerator::genCondition(const ParseNode* condNode) {
    // CONDITION -> EXPRESSION CONDITION_TAIL
    string lhs = genExpression(condNode->children[0].get());
    const ParseNode* tail = condNode->children[1].get();

    // Bare boolean condition (e.g., agar (s.passed) or agar (true))
    if (tail->children.size() == 1 && tail->children[0]->label == "EPSILON") {
        return lhs;
    }

    // CONDITION_TAIL -> RELATIONAL_OPERATOR EXPRESSION
    string op  = tail->children[0]->children[0]->token.value;
    string rhs = genExpression(tail->children[1].get());
    string t   = newTemp();
    emit(t + " = " + lhs + " " + op + " " + rhs);
    return t;
}

string CodeGenerator::genExpression(const ParseNode* exprNode) {
    // EXPRESSION -> TERM EXPRESSION_TAIL
    string left = genTerm(exprNode->children[0].get());
    const ParseNode* tail = exprNode->children[1].get();

    while (tail && tail->children.size() == 3) {
        string op    = tail->children[0]->token.value;
        string right = genTerm(tail->children[1].get());
        string t     = newTemp();
        emit(t + " = " + left + " " + op + " " + right);
        left = t;
        tail = tail->children[2].get();
    }
    return left;
}

string CodeGenerator::genTerm(const ParseNode* termNode) {
    // TERM -> FACTOR TERM_TAIL
    string left = genFactor(termNode->children[0].get());
    const ParseNode* tail = termNode->children[1].get();

    while (tail && tail->children.size() == 3) {
        string op    = tail->children[0]->token.value;
        string right = genFactor(tail->children[1].get());
        string t     = newTemp();
        emit(t + " = " + left + " " + op + " " + right);
        left = t;
        tail = tail->children[2].get();
    }
    return left;
}

string CodeGenerator::genFactor(const ParseNode* factorNode) {
    // FACTOR -> ( EXPRESSION ) | VARIABLE | literal
    if (factorNode->children.size() == 3) {
        return genExpression(factorNode->children[1].get());
    }

    const ParseNode* child = factorNode->children[0].get();
    if (child->label == "VARIABLE") {
        return genVariableRead(child);
    }

    // Literal leaf (INT, FLOAT, BOOL, CHAR, STRING)
    return child->token.value;
}

string CodeGenerator::genVariableRead(const ParseNode* varNode) {
    // VARIABLE -> IDENTIFIER VARIABLE_TAIL
    return genChainRead(varNode->children[0]->token, varNode->children[1].get());
}

string CodeGenerator::genVariableTarget(const ParseNode* varNode) {
    // VARIABLE -> IDENTIFIER VARIABLE_TAIL
    return genChainTarget(varNode->children[0]->token, varNode->children[1].get());
}

string CodeGenerator::genChainRead(const Token& baseTok, const ParseNode* varTail) {
    string currentAddr = baseTok.value;
    string currentType = lookupVarType(baseTok.value);
    const ParseNode* tail = varTail;

    while (tail && tail->children.size() == 3) {
        const Token& fieldTok = tail->children[1]->token;
        auto structIt = structFields_.find(currentType);
        if (structIt == structFields_.end() || !structIt->second.count(fieldTok.value)) {
            reportError(fieldTok.line, "could not resolve field '" + fieldTok.value +
                                       "' on type '" + currentType + "' in symbol table");
            return currentAddr;
        }

        const FieldInfo& info = structIt->second.at(fieldTok.value);
        string t = newTemp();
        emit(t + " = " + currentAddr + "[" + to_string(info.offset) + "]");
        currentAddr = t;
        currentType = info.type;
        tail = tail->children[2].get();
    }
    return currentAddr;
}

string CodeGenerator::genChainTarget(const Token& baseTok, const ParseNode* varTail) {
    // Collect any ".field" hops; load intermediate hops into temporaries,
    // and return the final addressable location ("x" or "base[offset]").
    vector<Token> fields;
    const ParseNode* tail = varTail;
    while (tail && tail->children.size() == 3) {
        fields.push_back(tail->children[1]->token);
        tail = tail->children[2].get();
    }

    if (fields.empty()) {
        return baseTok.value;
    }

    string currentAddr = baseTok.value;
    string currentType = lookupVarType(baseTok.value);

    for (size_t i = 0; i < fields.size(); ++i) {
        const Token& fieldTok = fields[i];
        auto structIt = structFields_.find(currentType);
        if (structIt == structFields_.end() || !structIt->second.count(fieldTok.value)) {
            reportError(fieldTok.line, "could not resolve field '" + fieldTok.value +
                                       "' on type '" + currentType + "' in symbol table");
            return currentAddr;
        }

        const FieldInfo& info = structIt->second.at(fieldTok.value);
        string indexed = currentAddr + "[" + to_string(info.offset) + "]";

        if (i + 1 == fields.size()) {
            return indexed; // Final l-value target (e.g., pet[0])
        }

        string t = newTemp();
        emit(t + " = " + indexed);
        currentAddr = t;
        currentType = info.type;
    }
    return currentAddr;
}

// ---------- File Output & Public Entry Points ----------

bool CodeGenerator::writeCode(const string& path, const vector<string>& lines) {
    FileIO::ensureParentDir(path);
    ofstream out(path);
    if (!out) return false;
    for (const string& line : lines) {
        out << line << "\n";
    }
    return out.good();
}

void CodeGenerator::printCode() const {
    cout << "THREE-ADDRESS CODE (TAC)\n";
    for (const string& line : code_) {
        cout << line << "\n";
    }
}

bool CodeGenerator::generate(const ParseNode* root, const vector<SymbolEntry>& symbols) {
    resetErrors();
    code_.clear();
    scopeStack_.clear();
    tempCounter_  = 0;
    labelCounter_ = 0;
    karoCounter_  = 0;
    blockCounter_ = 0;

    loadSymbolTable(symbols);

    scopeStack_.push_back("global");
    genNode(root);
    scopeStack_.pop_back();

    return !hasErrors();
}

bool CodeGenerator::run(const string& treePath, const string& tablePath, const string& outPath) {
    auto root = FileIO::readParseTree(treePath);
    if (!root) {
        reportError(0, "could not read '" + treePath + "' (run the parser first)");
        return failAndClean(outPath);
    }

    vector<SymbolEntry> symbols;
    if (!FileIO::readSymbolTable(tablePath, symbols)) {
        reportError(0, "could not read '" + tablePath + "' (run the semantic analyzer first)");
        return failAndClean(outPath);
    }

    if (!generate(root.get(), symbols)) {
        return failAndClean(outPath, "Code generation failed. " + outPath + " was not generated.");
    }

    if (!writeCode(outPath, code_)) {
        reportError(0, "could not write '" + outPath + "'");
        return failAndClean(outPath);
    }

    printCode();
    cout << "\nIntermediate code generation passed. TAC written to " << outPath << "\n";
    return true;
}
}



int main(int argc, char* argv[]) {
    string treePath  = (argc >= 2) ? argv[1] : "output/parse_tree.txt";
    string tablePath = (argc >= 3) ? argv[2] : "output/symbol_table.txt";
    string outPath   = (argc >= 4) ? argv[3] : "output/intermediate.txt";

    citu::CodeGenerator codegen;
    return codegen.run(treePath, tablePath, outPath) ? 0 : 1;
}