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
// ---------- TACInstr Serialization & Parsing ----------

string Optimizer::TACInstr::toString() const {
    switch (kind) {
        case Kind::LABEL:    return "LABEL " + label;
        case Kind::GOTO:     return "GOTO " + label;
        case Kind::IF_FALSE: return "IF_FALSE " + arg1 + " GOTO " + label;
        case Kind::READ:     return "READ " + lhs;
        case Kind::PRINT:    return "PRINT " + arg1;
        case Kind::COPY:     return lhs + " = " + arg1;
        case Kind::BINARY:   return lhs + " = " + arg1 + " " + op + " " + arg2;
    }
    return "";
}

bool Optimizer::isBinaryOp(const string& tok) {
    return tok == "+" || tok == "-" || tok == "*" || tok == "/" || tok == "%" ||
           tok == "==" || tok == "!=" || tok == "<" || tok == ">" ||
           tok == "<=" || tok == ">=";
}

bool Optimizer::parseInstruction(const string& rawLine, TACInstr& out) {
    string line = FileIO::trim(rawLine);
    if (line.empty()) return false;

    if (line.rfind("LABEL ", 0) == 0) {
        out = {};
        out.kind  = Kind::LABEL;
        out.label = FileIO::trim(line.substr(6));
        return !out.label.empty();
    }

    if (line.rfind("GOTO ", 0) == 0) {
        out = {};
        out.kind  = Kind::GOTO;
        out.label = FileIO::trim(line.substr(5));
        return !out.label.empty();
    }

    if (line.rfind("IF_FALSE ", 0) == 0) {
        size_t gotoPos = line.rfind(" GOTO ");
        if (gotoPos == string::npos) return false;
        out = {};
        out.kind  = Kind::IF_FALSE;
        out.arg1  = FileIO::trim(line.substr(9, gotoPos - 9));
        out.label = FileIO::trim(line.substr(gotoPos + 6));
        return !out.arg1.empty() && !out.label.empty();
    }

    if (line.rfind("READ ", 0) == 0) {
        out = {};
        out.kind = Kind::READ;
        out.lhs  = FileIO::trim(line.substr(5));
        return !out.lhs.empty();
    }

    if (line.rfind("PRINT ", 0) == 0) {
        out = {};
        out.kind = Kind::PRINT;
        out.arg1 = FileIO::trim(line.substr(6));
        return !out.arg1.empty();
    }

    // Assignment: lhs = rhs (split on first " = " so '=' inside string literals is safe)
    size_t eqPos = line.find(" = ");
    if (eqPos == string::npos) return false;

    string lhs = FileIO::trim(line.substr(0, eqPos));
    string rhs = FileIO::trim(line.substr(eqPos + 3));
    if (lhs.empty() || rhs.empty()) return false;

    // String or char literal on RHS is always a simple copy
    if (isStringLiteral(rhs) || isCharLiteral(rhs)) {
        out = {};
        out.kind = Kind::COPY;
        out.lhs  = lhs;
        out.arg1 = rhs;
        return true;
    }

    // Check if RHS is "arg1 op arg2"
    istringstream iss(rhs);
    vector<string> parts;
    string tok;
    while (iss >> tok) parts.push_back(tok);

    if (parts.size() == 3 && isBinaryOp(parts[1])) {
        out = {};
        out.kind = Kind::BINARY;
        out.lhs  = lhs;
        out.arg1 = parts[0];
        out.op   = parts[1];
        out.arg2 = parts[2];
        return true;
    }

    if (parts.size() == 1) {
        out = {};
        out.kind = Kind::COPY;
        out.lhs  = lhs;
        out.arg1 = parts[0];
        return true;
    }

    return false;
}

// ---------- Literal & Operand Helpers ----------

bool Optimizer::isIntLiteral(const string& s) {
    if (s.empty()) return false;
    size_t i = (s[0] == '-') ? 1 : 0;
    if (i >= s.size()) return false;
    for (; i < s.size(); ++i) {
        if (!isdigit(static_cast<unsigned char>(s[i]))) return false;
    }
    return true;
}

bool Optimizer::isFloatLiteral(const string& s) {
    if (s.empty()) return false;
    size_t i = (s[0] == '-') ? 1 : 0;
    bool seenDot = false;
    int digitsBefore = 0;
    int digitsAfter  = 0;
    for (; i < s.size(); ++i) {
        if (s[i] == '.') {
            if (seenDot) return false;
            seenDot = true;
        } else if (isdigit(static_cast<unsigned char>(s[i]))) {
            if (seenDot) ++digitsAfter;
            else ++digitsBefore;
        } else {
            return false;
        }
    }
    return seenDot && digitsBefore > 0 && digitsAfter > 0;
}

bool Optimizer::isNumericLiteral(const string& s) {
    return isIntLiteral(s) || isFloatLiteral(s);
}

bool Optimizer::isBoolLiteral(const string& s) {
    return s == "true" || s == "false";
}

bool Optimizer::isStringLiteral(const string& s) {
    return s.size() >= 2 && s.front() == '"' && s.back() == '"';
}

bool Optimizer::isCharLiteral(const string& s) {
    return s.size() >= 2 && s.front() == '\'' && s.back() == '\'';
}

bool Optimizer::isConstant(const string& s) {
    return isNumericLiteral(s) || isBoolLiteral(s) ||
           isStringLiteral(s) || isCharLiteral(s);
}

bool Optimizer::isIndexed(const string& s) {
    return s.find('[') != string::npos;
}

bool Optimizer::isVariable(const string& s) {
    return !s.empty() && !isConstant(s) && !isIndexed(s);
}

bool Optimizer::isTemp(const string& s) {
    if (s.size() < 2 || s[0] != 't') return false;
    for (size_t i = 1; i < s.size(); ++i) {
        if (!isdigit(static_cast<unsigned char>(s[i]))) return false;
    }
    return true;
}

string Optimizer::baseNameOf(const string& operand) {
    size_t bracket = operand.find('[');
    if (bracket != string::npos) {
        return operand.substr(0, bracket);
    }
    return operand;
}

string Optimizer::formatFloat(double val) {
    ostringstream oss;
    oss << fixed << setprecision(6) << val;
    string s = oss.str();
    size_t dot = s.find('.');
    if (dot != string::npos) {
        while (s.size() > dot + 2 && s.back() == '0') {
            s.pop_back();
        }
    }
    return s;
}

// ---------- Basic Blocks & Control Flow Graph ----------

void Optimizer::buildCFG() {
    blocks_.clear();
    if (instrs_.empty()) return;

    size_t n = instrs_.size();
    vector<bool> isLeader(n, false);

    // Leader Rule 1: First instruction is a leader.
    isLeader[0] = true;

    for (size_t i = 0; i < n; ++i) {
        // Leader Rule 2: Any jump target (LABEL) is a leader.
        if (instrs_[i].kind == Kind::LABEL) {
            isLeader[i] = true;
        }
        // Leader Rule 3: Instruction immediately following a jump is a leader.
        if (instrs_[i].kind == Kind::GOTO || instrs_[i].kind == Kind::IF_FALSE) {
            if (i + 1 < n) isLeader[i + 1] = true;
        }
    }

    // Partition instructions into Basic Blocks.
    map<string, int> labelToBlock;
    for (size_t i = 0; i < n; ++i) {
        if (isLeader[i]) {
            BasicBlock bb;
            bb.id = static_cast<int>(blocks_.size()) + 1;
            blocks_.push_back(move(bb));
        }
        int curIdx = static_cast<int>(blocks_.size()) - 1;
        if (instrs_[i].kind == Kind::LABEL) {
            labelToBlock[instrs_[i].label] = curIdx;
        }
        blocks_.back().instrs.push_back(instrs_[i]);
    }

    // Wire directed CFG edges (successors and predecessors).
    auto addEdge = [&](int from, int to) {
        if (to < 0 || to >= static_cast<int>(blocks_.size())) return;
        auto& succ = blocks_[from].successors;
        if (find(succ.begin(), succ.end(), to) == succ.end()) {
            succ.push_back(to);
            blocks_[to].predecessors.push_back(from);
        }
    };

    for (int i = 0; i < static_cast<int>(blocks_.size()); ++i) {
        const TACInstr& last = blocks_[i].instrs.back();
        if (last.kind == Kind::GOTO) {
            auto it = labelToBlock.find(last.label);
            if (it != labelToBlock.end()) addEdge(i, it->second);
        } else if (last.kind == Kind::IF_FALSE) {
            if (i + 1 < static_cast<int>(blocks_.size())) addEdge(i, i + 1);
            auto it = labelToBlock.find(last.label);
            if (it != labelToBlock.end()) addEdge(i, it->second);
        } else {
            if (i + 1 < static_cast<int>(blocks_.size())) addEdge(i, i + 1);
        }
    }
}

void Optimizer::flattenBlocks() {
    instrs_.clear();
    for (const BasicBlock& bb : blocks_) {
        for (const TACInstr& ins : bb.instrs) {
            instrs_.push_back(ins);
        }
    }
}

// ---------- Pass 1 & 4: Constant Folding, Algebraic Simplification & Strength Reduction ----------

bool Optimizer::runConstantFoldingAndAlgebraic() {
    bool changed = false;

    for (BasicBlock& bb : blocks_) {
        vector<TACInstr> updated;
        updated.reserve(bb.instrs.size());

        for (TACInstr ins : bb.instrs) {
            // Fold constant conditional branches:
            //   IF_FALSE false GOTO L  -->  GOTO L
            //   IF_FALSE true  GOTO L  -->  (removed, falls through)
            if (ins.kind == Kind::IF_FALSE) {
                if (ins.arg1 == "false") {
                    ins.kind = Kind::GOTO;
                    ins.arg1.clear();
                    updated.push_back(ins);
                    changed = true;
                    continue;
                }
                if (ins.arg1 == "true") {
                    changed = true;
                    continue;
                }
                updated.push_back(ins);
                continue;
            }

            if (ins.kind != Kind::BINARY) {
                updated.push_back(ins);
                continue;
            }

            const string& a  = ins.arg1;
            const string& op = ins.op;
            const string& b  = ins.arg2;

            // --- Constant Folding ---
            if (isIntLiteral(a) && isIntLiteral(b)) {
                long long x = stoll(a);
                long long y = stoll(b);
                string folded;
                bool ok = true;

                if      (op == "+")  folded = to_string(x + y);
                else if (op == "-")  folded = to_string(x - y);
                else if (op == "*")  folded = to_string(x * y);
                else if (op == "/")  { if (y != 0) folded = to_string(x / y); else ok = false; }
                else if (op == "%")  { if (y != 0) folded = to_string(x % y); else ok = false; }
                else if (op == "==") folded = (x == y) ? "true" : "false";
                else if (op == "!=") folded = (x != y) ? "true" : "false";
                else if (op == "<")  folded = (x <  y) ? "true" : "false";
                else if (op == ">")  folded = (x >  y) ? "true" : "false";
                else if (op == "<=") folded = (x <= y) ? "true" : "false";
                else if (op == ">=") folded = (x >= y) ? "true" : "false";
                else ok = false;

                if (ok) {
                    ins.kind = Kind::COPY;
                    ins.arg1 = folded;
                    ins.op.clear();
                    ins.arg2.clear();
                    updated.push_back(ins);
                    changed = true;
                    continue;
                }
            } else if (isNumericLiteral(a) && isNumericLiteral(b)) {
                double x = stod(a);
                double y = stod(b);
                string folded;
                bool ok = true;

                if      (op == "+")  folded = formatFloat(x + y);
                else if (op == "-")  folded = formatFloat(x - y);
                else if (op == "*")  folded = formatFloat(x * y);
                else if (op == "/")  { if (y != 0.0) folded = formatFloat(x / y); else ok = false; }
                else if (op == "==") folded = (x == y) ? "true" : "false";
                else if (op == "!=") folded = (x != y) ? "true" : "false";
                else if (op == "<")  folded = (x <  y) ? "true" : "false";
                else if (op == ">")  folded = (x >  y) ? "true" : "false";
                else if (op == "<=") folded = (x <= y) ? "true" : "false";
                else if (op == ">=") folded = (x >= y) ? "true" : "false";
                else ok = false;

                if (ok) {
                    ins.kind = Kind::COPY;
                    ins.arg1 = folded;
                    ins.op.clear();
                    ins.arg2.clear();
                    updated.push_back(ins);
                    changed = true;
                    continue;
                }
            } else if ((isBoolLiteral(a) && isBoolLiteral(b)) ||
                       (isCharLiteral(a) && isCharLiteral(b)) ||
                       (isStringLiteral(a) && isStringLiteral(b))) {
                if (op == "==" || op == "!=") {
                    bool eq = (a == b);
                    ins.kind = Kind::COPY;
                    ins.arg1 = ((op == "==") ? eq : !eq) ? "true" : "false";
                    ins.op.clear();
                    ins.arg2.clear();
                    updated.push_back(ins);
                    changed = true;
                    continue;
                }
            }

            // --- Algebraic Simplification ---
            auto isZero = [](const string& s) { return s == "0" || s == "0.0"; };
            auto isOne  = [](const string& s) { return s == "1" || s == "1.0"; };
            auto isTwo  = [](const string& s) { return s == "2" || s == "2.0"; };

            if (op == "+" && isZero(b)) {
                ins.kind = Kind::COPY; ins.arg1 = a; ins.op.clear(); ins.arg2.clear();
                changed = true;
            } else if (op == "+" && isZero(a)) {
                ins.kind = Kind::COPY; ins.arg1 = b; ins.op.clear(); ins.arg2.clear();
                changed = true;
            } else if (op == "-" && isZero(b)) {
                ins.kind = Kind::COPY; ins.arg1 = a; ins.op.clear(); ins.arg2.clear();
                changed = true;
            } else if (op == "-" && a == b && isVariable(a)) {
                ins.kind = Kind::COPY; ins.arg1 = "0"; ins.op.clear(); ins.arg2.clear();
                changed = true;
            } else if (op == "*" && isOne(b)) {
                ins.kind = Kind::COPY; ins.arg1 = a; ins.op.clear(); ins.arg2.clear();
                changed = true;
            } else if (op == "*" && isOne(a)) {
                ins.kind = Kind::COPY; ins.arg1 = b; ins.op.clear(); ins.arg2.clear();
                changed = true;
            } else if (op == "*" && (isZero(a) || isZero(b))) {
                ins.kind = Kind::COPY; ins.arg1 = "0"; ins.op.clear(); ins.arg2.clear();
                changed = true;
            } else if (op == "/" && isOne(b)) {
                ins.kind = Kind::COPY; ins.arg1 = a; ins.op.clear(); ins.arg2.clear();
                changed = true;
            }
            // --- Strength Reduction (strictly within Citu TAC operators) ---
            else if (op == "*" && isTwo(b) && isVariable(a)) {
                ins.op = "+"; ins.arg2 = a; // x * 2 -> x + x
                changed = true;
            } else if (op == "*" && isTwo(a) && isVariable(b)) {
                ins.arg1 = b; ins.op = "+"; ins.arg2 = b; // 2 * x -> x + x
                changed = true;
            }

            updated.push_back(ins);
        }

        bb.instrs = move(updated);
    }

    return changed;
}

// ---------- Pass 2: Local Constant Propagation (per Basic Block) ----------

bool Optimizer::runConstantPropagation() {
    bool changed = false;

    for (BasicBlock& bb : blocks_) {
        map<string, string> constMap; // variable -> constant value

        auto replaceIfConst = [&](string& operand) {
            if (!isVariable(operand)) return;
            auto it = constMap.find(operand);
            if (it != constMap.end()) {
                operand = it->second;
                changed = true;
            }
        };

        for (TACInstr& ins : bb.instrs) {
            switch (ins.kind) {
                case Kind::BINARY:
                    replaceIfConst(ins.arg1);
                    replaceIfConst(ins.arg2);
                    constMap.erase(ins.lhs);
                    break;

                case Kind::COPY:
                    replaceIfConst(ins.arg1);
                    if (isVariable(ins.lhs)) {
                        if (isConstant(ins.arg1)) {
                            constMap[ins.lhs] = ins.arg1;
                        } else {
                            constMap.erase(ins.lhs);
                        }
                    }
                    break;

                case Kind::PRINT:
                case Kind::IF_FALSE:
                    replaceIfConst(ins.arg1);
                    break;

                case Kind::READ:
                    constMap.erase(ins.lhs);
                    break;

                case Kind::LABEL:
                case Kind::GOTO:
                    break;
            }
        }
    }

    return changed;
}

// ---------- Pass 3: Local Copy Propagation (per Basic Block) ----------

bool Optimizer::runCopyPropagation() {
    bool changed = false;

    for (BasicBlock& bb : blocks_) {
        map<string, string> copyMap; // dst -> src (both plain variables)

        auto resolveCopy = [&](const string& var) {
            string cur = var;
            set<string> visited;
            while (copyMap.count(cur) && !visited.count(cur)) {
                visited.insert(cur);
                cur = copyMap[cur];
            }
            return cur;
        };

        auto substitute = [&](string& operand) {
            if (!isVariable(operand)) return;
            string root = resolveCopy(operand);
            if (root != operand) {
                operand = root;
                changed = true;
            }
        };

        auto killVar = [&](const string& var) {
            copyMap.erase(var);
            for (auto it = copyMap.begin(); it != copyMap.end(); ) {
                if (it->second == var) it = copyMap.erase(it);
                else ++it;
            }
        };

        for (TACInstr& ins : bb.instrs) {
            switch (ins.kind) {
                case Kind::BINARY:
                    substitute(ins.arg1);
                    substitute(ins.arg2);
                    killVar(ins.lhs);
                    break;

                case Kind::COPY:
                    substitute(ins.arg1);
                    if (isVariable(ins.lhs)) {
                        killVar(ins.lhs);
                        if (isVariable(ins.arg1) && ins.lhs != ins.arg1) {
                            copyMap[ins.lhs] = ins.arg1;
                        }
                    }
                    break;

                case Kind::PRINT:
                case Kind::IF_FALSE:
                    substitute(ins.arg1);
                    break;

                case Kind::READ:
                    killVar(ins.lhs);
                    break;

                case Kind::LABEL:
                case Kind::GOTO:
                    break;
            }
        }
    }

    return changed;
}

// ---------- Pass 5: Local Common Subexpression Elimination (per Basic Block) ----------

bool Optimizer::runCommonSubexpressionElimination() {
    bool changed = false;

    for (BasicBlock& bb : blocks_) {
        struct ExprEntry {
            string op;
            string a;
            string b;
            string holder; // variable holding the computed result
        };
        vector<ExprEntry> avail;

        auto killDep = [&](const string& var) {
            avail.erase(remove_if(avail.begin(), avail.end(), [&](const ExprEntry& e) {
                return e.holder == var || e.a == var || e.b == var;
            }), avail.end());
        };

        for (TACInstr& ins : bb.instrs) {
            if (ins.kind == Kind::BINARY) {
                string a = ins.arg1;
                string b = ins.arg2;
                // Normalize commutative operators so (b + a) matches (a + b).
                if ((ins.op == "+" || ins.op == "*" || ins.op == "==" || ins.op == "!=") && b < a) {
                    swap(a, b);
                }

                bool found = false;
                for (const ExprEntry& e : avail) {
                    if (e.op == ins.op && e.a == a && e.b == b) {
                        ins.kind = Kind::COPY;
                        ins.arg1 = e.holder;
                        ins.op.clear();
                        ins.arg2.clear();
                        found = true;
                        changed = true;
                        break;
                    }
                }

                killDep(ins.lhs);
                if (!found && isVariable(ins.lhs) && ins.lhs != a && ins.lhs != b) {
                    avail.push_back({ins.op, a, b, ins.lhs});
                }
            } else if (ins.kind == Kind::COPY || ins.kind == Kind::READ) {
                killDep(ins.lhs);
                if (isIndexed(ins.lhs)) {
                    // Conservative invalidation if a struct field is modified
                    killDep(baseNameOf(ins.lhs));
                }
            }
        }
    }

    return changed;
}

// ---------- Pass 6a: Unreachable Code & Unused Label Elimination (via CFG) ----------

bool Optimizer::runUnreachableCodeElimination() {
    if (blocks_.empty()) return false;

    // BFS from entry block B1 (index 0)
    vector<bool> reachable(blocks_.size(), false);
    queue<int> q;
    reachable[0] = true;
    q.push(0);

    while (!q.empty()) {
        int cur = q.front();
        q.pop();
        for (int next : blocks_[cur].successors) {
            if (!reachable[next]) {
                reachable[next] = true;
                q.push(next);
            }
        }
    }

    bool changed = false;
    vector<BasicBlock> liveBlocks;
    for (size_t i = 0; i < blocks_.size(); ++i) {
        if (reachable[i]) {
            liveBlocks.push_back(move(blocks_[i]));
        } else {
            changed = true;
        }
    }
    blocks_ = move(liveBlocks);

    // Remove redundant fall-through GOTOs (GOTO L immediately followed by LABEL L).
    for (size_t i = 0; i + 1 < blocks_.size(); ++i) {
        if (!blocks_[i].instrs.empty() && !blocks_[i + 1].instrs.empty()) {
            const TACInstr& last = blocks_[i].instrs.back();
            const TACInstr& nextFirst = blocks_[i + 1].instrs.front();
            if (last.kind == Kind::GOTO && nextFirst.kind == Kind::LABEL &&
                last.label == nextFirst.label) {
                blocks_[i].instrs.pop_back();
                changed = true;
            }
        }
    }

    // Collect all labels still targeted by any remaining GOTO / IF_FALSE.
    set<string> referencedLabels;
    for (const BasicBlock& bb : blocks_) {
        for (const TACInstr& ins : bb.instrs) {
            if (ins.kind == Kind::GOTO || ins.kind == Kind::IF_FALSE) {
                referencedLabels.insert(ins.label);
            }
        }
    }

    // Remove unreferenced LABEL instructions and empty blocks.
    for (BasicBlock& bb : blocks_) {
        size_t before = bb.instrs.size();
        bb.instrs.erase(remove_if(bb.instrs.begin(), bb.instrs.end(), [&](const TACInstr& ins) {
            return ins.kind == Kind::LABEL && referencedLabels.count(ins.label) == 0;
        }), bb.instrs.end());
        if (bb.instrs.size() != before) changed = true;
    }

    blocks_.erase(remove_if(blocks_.begin(), blocks_.end(), [](const BasicBlock& bb) {
        return bb.instrs.empty();
    }), blocks_.end());

    return changed;
}

// ---------- Pass 6b: Dead Code Elimination via Backward Live Variable Analysis ----------

bool Optimizer::runLiveVariableDCE() {
    if (blocks_.empty()) return false;

    size_t numBlocks = blocks_.size();
    vector<set<string>> useSet(numBlocks), defSet(numBlocks);
    vector<set<string>> liveIn(numBlocks), liveOut(numBlocks);

    // Collect all non-temporary user variables so final user assignments at
    // program exit are preserved even when not explicitly printed.
    set<string> userVars;
    for (const BasicBlock& bb : blocks_) {
        for (const TACInstr& ins : bb.instrs) {
            if (isVariable(ins.lhs) && !isTemp(ins.lhs)) userVars.insert(ins.lhs);
        }
    }

    auto recordUse = [](const string& operand, const set<string>& def, set<string>& use) {
        if (isVariable(operand)) {
            if (!def.count(operand)) use.insert(operand);
        } else if (isIndexed(operand)) {
            string base = baseNameOf(operand);
            if (!def.count(base)) use.insert(base);
        }
    };

    // Compute per-block use[b] and def[b]
    for (size_t b = 0; b < numBlocks; ++b) {
        for (const TACInstr& ins : blocks_[b].instrs) {
            switch (ins.kind) {
                case Kind::BINARY:
                    recordUse(ins.arg1, defSet[b], useSet[b]);
                    recordUse(ins.arg2, defSet[b], useSet[b]);
                    if (isVariable(ins.lhs)) defSet[b].insert(ins.lhs);
                    break;
                case Kind::COPY:
                    recordUse(ins.arg1, defSet[b], useSet[b]);
                    if (isIndexed(ins.lhs)) {
                        recordUse(ins.lhs, defSet[b], useSet[b]);
                    } else if (isVariable(ins.lhs)) {
                        defSet[b].insert(ins.lhs);
                    }
                    break;
                case Kind::PRINT:
                case Kind::IF_FALSE:
                    recordUse(ins.arg1, defSet[b], useSet[b]);
                    break;
                case Kind::READ:
                    if (isIndexed(ins.lhs)) recordUse(ins.lhs, defSet[b], useSet[b]);
                    else if (isVariable(ins.lhs)) defSet[b].insert(ins.lhs);
                    break;
                case Kind::LABEL:
                case Kind::GOTO:
                    break;
            }
        }
    }

    // Solve backward data-flow equations to fixed point:
    //   out[b] = union(in[s] for s in successors[b])  (plus userVars if exit block)
    //   in[b]  = use[b] U (out[b] - def[b])
    bool dfChanged = true;
    while (dfChanged) {
        dfChanged = false;
        for (int b = static_cast<int>(numBlocks) - 1; b >= 0; --b) {
            set<string> newOut;
            if (blocks_[b].successors.empty()) {
                newOut = userVars;
            } else {
                for (int succ : blocks_[b].successors) {
                    newOut.insert(liveIn[succ].begin(), liveIn[succ].end());
                }
            }

            set<string> newIn = useSet[b];
            for (const string& v : newOut) {
                if (!defSet[b].count(v)) newIn.insert(v);
            }

            if (newOut != liveOut[b] || newIn != liveIn[b]) {
                liveOut[b] = move(newOut);
                liveIn[b]  = move(newIn);
                dfChanged  = true;
            }
        }
    }

    // Walk backward within each block to eliminate dead assignments and self-copies.
    bool changed = false;
    for (size_t b = 0; b < numBlocks; ++b) {
        set<string> live = liveOut[b];
        vector<TACInstr> keptReversed;
        keptReversed.reserve(blocks_[b].instrs.size());

        for (auto it = blocks_[b].instrs.rbegin(); it != blocks_[b].instrs.rend(); ++it) {
            const TACInstr& ins = *it;

            // Remove redundant self-copies (x = x)
            if (ins.kind == Kind::COPY && ins.lhs == ins.arg1) {
                changed = true;
                continue;
            }

            // Remove dead pure assignments to plain variables (never remove READ,
            // PRINT, jumps, labels, or indexed struct stores s[k] = ...).
            if ((ins.kind == Kind::COPY || ins.kind == Kind::BINARY) &&
                isVariable(ins.lhs) && !live.count(ins.lhs)) {
                changed = true;
                continue;
            }

            // Instruction is live: update live set backward (kill def, add uses)
            if ((ins.kind == Kind::COPY || ins.kind == Kind::BINARY || ins.kind == Kind::READ) &&
                isVariable(ins.lhs)) {
                live.erase(ins.lhs);
            }

            auto addLive = [&](const string& op) {
                if (isVariable(op)) live.insert(op);
                else if (isIndexed(op)) live.insert(baseNameOf(op));
            };

            if (ins.kind == Kind::BINARY) {
                addLive(ins.arg1);
                addLive(ins.arg2);
            } else if (ins.kind == Kind::COPY) {
                addLive(ins.arg1);
                if (isIndexed(ins.lhs)) addLive(ins.lhs);
            } else if (ins.kind == Kind::PRINT || ins.kind == Kind::IF_FALSE) {
                addLive(ins.arg1);
            } else if (ins.kind == Kind::READ && isIndexed(ins.lhs)) {
                addLive(ins.lhs);
            }

            keptReversed.push_back(ins);
        }

        reverse(keptReversed.begin(), keptReversed.end());
        blocks_[b].instrs = move(keptReversed);
    }

    return changed;
}

// ---------- File I/O & Public Entry Points ----------

bool Optimizer::readLines(const string& path, vector<string>& lines) {
    lines.clear();
    ifstream in(path);
    if (!in) return false;
    string line;
    while (getline(in, line)) {
        if (!FileIO::trim(line).empty()) {
            lines.push_back(line);
        }
    }
    return true;
}

bool Optimizer::writeLines(const string& path, const vector<string>& lines) {
    FileIO::ensureParentDir(path);
    ofstream out(path);
    if (!out) return false;
    for (const string& line : lines) {
        out << line << "\n";
    }
    return out.good();
}

bool Optimizer::optimize(const vector<string>& inputLines) {
    resetErrors();
    instrs_.clear();
    blocks_.clear();
    outputLines_.clear();

    for (size_t i = 0; i < inputLines.size(); ++i) {
        TACInstr ins;
        if (!parseInstruction(inputLines[i], ins)) {
            reportError(static_cast<int>(i + 1), "malformed TAC instruction: '" + inputLines[i] + "'");
            return false;
        }
        instrs_.push_back(move(ins));
    }
    originalCount_ = instrs_.size();

    // Iterative fixed-point optimization loop
    bool changed = true;
    int maxIterations = 25;
    while (changed && maxIterations-- > 0) {
        changed = false;

        buildCFG();
        if (runConstantFoldingAndAlgebraic()) changed = true;
        if (runConstantPropagation())         changed = true;
        if (runCopyPropagation())             changed = true;
        if (runCommonSubexpressionElimination()) changed = true;

        flattenBlocks();
        buildCFG();
        if (runUnreachableCodeElimination())  changed = true;

        flattenBlocks();
        buildCFG();
        if (runLiveVariableDCE())             changed = true;

        flattenBlocks();
    }

    // Final CFG for optional --cfg display
    buildCFG();

    for (const TACInstr& ins : instrs_) {
        outputLines_.push_back(ins.toString());
    }
    return true;
}

void Optimizer::printCode() const {
    cout << "OPTIMIZED THREE-ADDRESS CODE (TAC)\n";
    for (const string& line : outputLines_) {
        cout << line << "\n";
    }
}

void Optimizer::printCFG() const {
    cout << "\nBASIC BLOCKS & CONTROL FLOW GRAPH (CFG)\n";
    for (const BasicBlock& bb : blocks_) {
        cout << "B" << bb.id << " (preds:";
        if (bb.predecessors.empty()) {
            cout << " ENTRY";
        } else {
            for (int p : bb.predecessors) cout << " B" << blocks_[p].id;
        }
        cout << " | succs:";
        if (bb.successors.empty()) {
            cout << " EXIT";
        } else {
            for (int s : bb.successors) cout << " B" << blocks_[s].id;
        }
        cout << ")\n";
        for (const TACInstr& ins : bb.instrs) {
            cout << "    " << ins.toString() << "\n";
        }
    }
}

bool Optimizer::run(const string& inPath, const string& outPath, bool showCfg) {
    vector<string> inputLines;
    if (!readLines(inPath, inputLines)) {
        reportError(0, "could not read '" + inPath + "' (run the code generator first)");
        return failAndClean(outPath);
    }

    if (!optimize(inputLines)) {
        return failAndClean(outPath, "Optimization failed. " + outPath + " was not generated.");
    }

    if (!writeLines(outPath, outputLines_)) {
        reportError(0, "could not write '" + outPath + "'");
        return failAndClean(outPath);
    }

    printCode();
    if (showCfg) {
        printCFG();
    }

    size_t saved = (originalCount_ >= outputLines_.size()) ? (originalCount_ - outputLines_.size()) : 0;
    cout << "\nOptimization passed (" << originalCount_ << " -> " << outputLines_.size()
         << " instructions, " << saved << " eliminated). Written to " << outPath << "\n";
    return true;
}

}
int main(int argc, char* argv[]) {
    bool showCfg = false;
    vector<string> positional;
    for (int i = 1; i < argc; ++i) {
        string arg = argv[i];
        if (arg == "--cfg") showCfg = true;
        else positional.push_back(arg);
    }

    string inPath  = (positional.size() >= 1) ? positional[0] : "output/intermediate.txt";
    string outPath = (positional.size() >= 2) ? positional[1] : "output/optimized.txt";

    citu::Optimizer optimizer;
    return optimizer.run(inPath, outPath, showCfg) ? 0 : 1;
}