#include "citu_common.h"

#include <algorithm>
#include <cmath>
#include <iomanip>
#include <queue>
#include <set>

namespace citu {

class Optimizer : public CompilerStage {
public:
    Optimizer() : CompilerStage("Optimizer") {}

    bool optimize(const vector<string>& inputLines);
    bool run(const string& inPath  = "output/intermediate.txt",
             const string& outPath = "output/optimized.txt",
             bool showCfg          = false);

    const vector<string>& optimizedCode() const { return outputLines_; }
    void printCode() const;
    void printCFG() const;

private:
    enum class Kind {
        LABEL,
        GOTO,
        IF_FALSE,
        READ,
        PRINT,
        COPY,
        BINARY
    };

    struct TACInstr {
        Kind kind = Kind::COPY;
        string lhs;    // destination for COPY, BINARY, READ
        string arg1;   // first operand for COPY, BINARY, PRINT, IF_FALSE
        string op;     // operator for BINARY (+ - * / % == != < > <= >=)
        string arg2;   // second operand for BINARY
        string label;  // target label for LABEL, GOTO, IF_FALSE

        string toString() const;
    };

    struct BasicBlock {
        int id = 0;                // 1-based block ID (B1, B2, ...)
        vector<TACInstr> instrs;
        vector<int> successors;    // 0-based indices into blocks_
        vector<int> predecessors;  // 0-based indices into blocks_
    };

    vector<TACInstr> instrs_;
    vector<BasicBlock> blocks_;
    vector<string> outputLines_;
    size_t originalCount_ = 0;

    // --- Parsing & serialization ---
    static bool parseInstruction(const string& rawLine, TACInstr& out);
    static bool readLines(const string& path, vector<string>& lines);
    static bool writeLines(const string& path, const vector<string>& lines);

    // --- Literal & operand helpers ---
    static bool isIntLiteral(const string& s);
    static bool isFloatLiteral(const string& s);
    static bool isNumericLiteral(const string& s);
    static bool isBoolLiteral(const string& s);
    static bool isStringLiteral(const string& s);
    static bool isCharLiteral(const string& s);
    static bool isConstant(const string& s);
    static bool isIndexed(const string& s);
    static bool isVariable(const string& s);
    static bool isTemp(const string& s);
    static string baseNameOf(const string& operand);
    static string formatFloat(double val);
    static bool isBinaryOp(const string& tok);

    // --- Basic blocks & CFG ---
    void buildCFG();
    void flattenBlocks();

    // --- Optimization passes ---
    bool runConstantFoldingAndAlgebraic();
    bool runConstantPropagation();
    bool runCopyPropagation();
    bool runCommonSubexpressionElimination();
    bool runUnreachableCodeElimination();
    bool runLiveVariableDCE();
};
}