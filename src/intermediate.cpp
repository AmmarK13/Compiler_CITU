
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
}


int main (){return 0;}