// Citu v2.0 Target Code Generator (Stage 6 - Low-Level C Backend)
// Reads output/optimized.txt (or output/intermediate.txt) and output/symbol_table.txt,
// lowers linear TAC 1-to-1 into flat, self-contained C code, and writes output/target.c.

#include "citu_common.h"

#include <set>

namespace citu {

class TargetCodeGenerator : public CompilerStage {
public:
    TargetCodeGenerator() : CompilerStage("TargetCodeGen") {}

    bool generate(const vector<string>& tacLines, const vector<SymbolEntry>& symbols);
    bool run(const string& tacPath   = "output/optimized.txt",
             const string& tablePath = "output/symbol_table.txt",
             const string& outPath   = "output/target.c");

    const string& generatedCode() const { return cCode_; }

private:
    enum class Kind { LABEL, GOTO, IF_FALSE, READ, PRINT, COPY, BINARY };

    struct TACInstr {
        Kind kind = Kind::COPY;
        string lhs;
        string arg1;
        string op;
        string arg2;
        string label;
    };

    struct StructDef {
        string name;
        vector<pair<string, string>> fields; // indexed by 0-based offset: { fieldName, fieldType }
    };

    vector<StructDef> structOrder_;
    map<string, size_t> structIndex_;     // structName -> index in structOrder_
    map<string, string> varTypes_;        // variable/temp name -> Citu data type
    vector<string> userVarOrder_;         // declaration order for user variables
    vector<string> tempOrder_;            // declaration order for compiler temporaries
    set<string> declaredNames_;
    string cCode_;

    // --- Parsing & operand helpers ---
    static bool isBinaryOp(const string& tok);
    static bool parseInstruction(const string& rawLine, TACInstr& out);
    static bool readLines(const string& path, vector<string>& lines);
    static bool isIntLiteral(const string& s);
    static bool isFloatLiteral(const string& s);
    static bool isBoolLiteral(const string& s);
    static bool isStringLiteral(const string& s);
    static bool isCharLiteral(const string& s);
    static bool parseIndexed(const string& s, string& baseOut, int& slotOut);

    // --- Type & C-mapping helpers ---
    void loadSymbolTable(const vector<SymbolEntry>& symbols);
    string inferOperandType(const string& operand) const;
    void inferTempTypes(const vector<TACInstr>& instrs);
    string toCExpr(const string& operand) const;
    static string cDeclFor(const string& cituType, const string& varName);
    static string sanitizeIdent(const string& name);
};

// ---------- Parsing & Operand Helpers ----------

bool TargetCodeGenerator::isBinaryOp(const string& tok) {
    return tok == "+" || tok == "-" || tok == "*" || tok == "/" || tok == "%" ||
           tok == "==" || tok == "!=" || tok == "<" || tok == ">" ||
           tok == "<=" || tok == ">=";
}

bool TargetCodeGenerator::isIntLiteral(const string& s) {
    if (s.empty()) return false;
    size_t i = (s[0] == '-') ? 1 : 0;
    if (i >= s.size()) return false;
    for (; i < s.size(); ++i) {
        if (!isdigit(static_cast<unsigned char>(s[i]))) return false;
    }
    return true;
}

bool TargetCodeGenerator::isFloatLiteral(const string& s) {
    if (s.empty()) return false;
    size_t i = (s[0] == '-') ? 1 : 0;
    bool seenDot = false;
    int before = 0, after = 0;
    for (; i < s.size(); ++i) {
        if (s[i] == '.') {
            if (seenDot) return false;
            seenDot = true;
        } else if (isdigit(static_cast<unsigned char>(s[i]))) {
            if (seenDot) ++after;
            else ++before;
        } else {
            return false;
        }
    }
    return seenDot && before > 0 && after > 0;
}

bool TargetCodeGenerator::isBoolLiteral(const string& s) {
    return s == "true" || s == "false";
}

bool TargetCodeGenerator::isStringLiteral(const string& s) {
    return s.size() >= 2 && s.front() == '"' && s.back() == '"';
}

bool TargetCodeGenerator::isCharLiteral(const string& s) {
    return s.size() >= 2 && s.front() == '\'' && s.back() == '\'';
}

bool TargetCodeGenerator::parseIndexed(const string& s, string& baseOut, int& slotOut) {
    size_t open  = s.find('[');
    size_t close = s.rfind(']');
    if (open == string::npos || close == string::npos || close <= open + 1) return false;
    baseOut = s.substr(0, open);
    try {
        slotOut = stoi(s.substr(open + 1, close - open - 1));
    } catch (...) {
        return false;
    }
    return true;
}

bool TargetCodeGenerator::parseInstruction(const string& rawLine, TACInstr& out) {
    string line = FileIO::trim(rawLine);
    if (line.empty()) return false;

    if (line.rfind("LABEL ", 0) == 0) {
        out = {}; out.kind = Kind::LABEL; out.label = FileIO::trim(line.substr(6));
        return !out.label.empty();
    }
    if (line.rfind("GOTO ", 0) == 0) {
        out = {}; out.kind = Kind::GOTO; out.label = FileIO::trim(line.substr(5));
        return !out.label.empty();
    }
    if (line.rfind("IF_FALSE ", 0) == 0) {
        size_t gotoPos = line.rfind(" GOTO ");
        if (gotoPos == string::npos) return false;
        out = {}; out.kind = Kind::IF_FALSE;
        out.arg1  = FileIO::trim(line.substr(9, gotoPos - 9));
        out.label = FileIO::trim(line.substr(gotoPos + 6));
        return !out.arg1.empty() && !out.label.empty();
    }
    if (line.rfind("READ ", 0) == 0) {
        out = {}; out.kind = Kind::READ; out.lhs = FileIO::trim(line.substr(5));
        return !out.lhs.empty();
    }
    if (line.rfind("PRINT ", 0) == 0) {
        out = {}; out.kind = Kind::PRINT; out.arg1 = FileIO::trim(line.substr(6));
        return !out.arg1.empty();
    }

    size_t eqPos = line.find(" = ");
    if (eqPos == string::npos) return false;

    string lhs = FileIO::trim(line.substr(0, eqPos));
    string rhs = FileIO::trim(line.substr(eqPos + 3));
    if (lhs.empty() || rhs.empty()) return false;

    if (isStringLiteral(rhs) || isCharLiteral(rhs)) {
        out = {}; out.kind = Kind::COPY; out.lhs = lhs; out.arg1 = rhs;
        return true;
    }

    istringstream iss(rhs);
    vector<string> parts;
    string tok;
    while (iss >> tok) parts.push_back(tok);

    if (parts.size() == 3 && isBinaryOp(parts[1])) {
        out = {}; out.kind = Kind::BINARY;
        out.lhs = lhs; out.arg1 = parts[0]; out.op = parts[1]; out.arg2 = parts[2];
        return true;
    }
    if (parts.size() == 1) {
        out = {}; out.kind = Kind::COPY; out.lhs = lhs; out.arg1 = parts[0];
        return true;
    }
    return false;
}

bool TargetCodeGenerator::readLines(const string& path, vector<string>& lines) {
    lines.clear();
    ifstream in(path);
    if (!in) return false;
    string line;
    while (getline(in, line)) {
        if (!FileIO::trim(line).empty()) lines.push_back(line);
    }
    return true;
}

// ---------- Symbol Table & Type Inference ----------

void TargetCodeGenerator::loadSymbolTable(const vector<SymbolEntry>& symbols) {
    structOrder_.clear();
    structIndex_.clear();
    varTypes_.clear();
    userVarOrder_.clear();
    tempOrder_.clear();
    declaredNames_.clear();

    for (const SymbolEntry& e : symbols) {
        if (e.kind == "struct") {
            if (!structIndex_.count(e.name)) {
                structIndex_[e.name] = structOrder_.size();
                structOrder_.push_back({e.name, {}});
            }
        } else if (e.kind == "field") {
            auto it = structIndex_.find(e.scope);
            if (it != structIndex_.end() && e.offset >= 0) {
                auto& fields = structOrder_[it->second].fields;
                if (static_cast<size_t>(e.offset) >= fields.size()) {
                    fields.resize(static_cast<size_t>(e.offset) + 1);
                }
                fields[static_cast<size_t>(e.offset)] = {e.name, e.dataType};
            }
        } else if (e.kind == "var") {
            if (!declaredNames_.count(e.name)) {
                declaredNames_.insert(e.name);
                varTypes_[e.name] = e.dataType;
                userVarOrder_.push_back(e.name);
            }
        }
    }
}

string TargetCodeGenerator::inferOperandType(const string& operand) const {
    if (isIntLiteral(operand))    return "int";
    if (isFloatLiteral(operand))  return "float";
    if (isBoolLiteral(operand))   return "bool";
    if (isCharLiteral(operand))   return "char";
    if (isStringLiteral(operand)) return "string";

    string base;
    int slot = -1;
    if (parseIndexed(operand, base, slot)) {
        string baseType = inferOperandType(base);
        auto it = structIndex_.find(baseType);
        if (it != structIndex_.end() && slot >= 0 &&
            static_cast<size_t>(slot) < structOrder_[it->second].fields.size()) {
            return structOrder_[it->second].fields[static_cast<size_t>(slot)].second;
        }
        return "int";
    }

    auto it = varTypes_.find(operand);
    return (it != varTypes_.end()) ? it->second : "int";
}

void TargetCodeGenerator::inferTempTypes(const vector<TACInstr>& instrs) {
    for (const TACInstr& ins : instrs) {
        if (ins.kind != Kind::COPY && ins.kind != Kind::BINARY) continue;
        string base;
        int slot = -1;
        if (parseIndexed(ins.lhs, base, slot)) continue; // struct field store

        if (declaredNames_.count(ins.lhs)) continue; // already known variable or temp

        string inferred = "int";
        if (ins.kind == Kind::COPY) {
            inferred = inferOperandType(ins.arg1);
        } else if (ins.kind == Kind::BINARY) {
            if (ins.op == "==" || ins.op == "!=" || ins.op == "<" ||
                ins.op == ">"  || ins.op == "<=" || ins.op == ">=") {
                inferred = "bool";
            } else if (ins.op == "%") {
                inferred = "int";
            } else {
                string t1 = inferOperandType(ins.arg1);
                string t2 = inferOperandType(ins.arg2);
                inferred = (t1 == "float" || t2 == "float") ? "float" : "int";
            }
        }

        declaredNames_.insert(ins.lhs);
        varTypes_[ins.lhs] = inferred;
        tempOrder_.push_back(ins.lhs);
    }
}

string TargetCodeGenerator::sanitizeIdent(const string& name) {
    // Prefix C keywords that aren't Citu keywords so generated C always compiles cleanly.
    static const set<string> cReserved = {
        "auto", "break", "case", "const", "continue", "default", "do", "double",
        "enum", "extern", "for", "goto", "if", "inline", "long", "register",
        "restrict", "return", "short", "signed", "sizeof", "static", "struct",
        "switch", "typedef", "union", "unsigned", "void", "volatile", "while", "main"
    };
    return cReserved.count(name) ? ("citu_" + name) : name;
}

string TargetCodeGenerator::toCExpr(const string& operand) const {
    if (isIntLiteral(operand) || isFloatLiteral(operand) || isBoolLiteral(operand) ||
        isCharLiteral(operand) || isStringLiteral(operand)) {
        return operand;
    }
    string base;
    int slot = -1;
    if (parseIndexed(operand, base, slot)) {
        return sanitizeIdent(base) + ".f" + to_string(slot);
    }
    return sanitizeIdent(operand);
}

string TargetCodeGenerator::cDeclFor(const string& cituType, const string& varName) {
    string id = sanitizeIdent(varName);
    if (cituType == "int")    return "long long " + id + " = 0;";
    if (cituType == "float")  return "double " + id + " = 0.0;";
    if (cituType == "bool")   return "bool " + id + " = false;";
    if (cituType == "char")   return "char " + id + " = '\\0';";
    if (cituType == "string") return "char " + id + "[256] = \"\";";
    return "Struct_" + cituType + " " + id + " = {0};";
}

// ---------- C Code Generation ----------

bool TargetCodeGenerator::generate(const vector<string>& tacLines,
                                   const vector<SymbolEntry>& symbols) {
    resetErrors();
    cCode_.clear();

    vector<TACInstr> instrs;
    for (size_t i = 0; i < tacLines.size(); ++i) {
        TACInstr ins;
        if (!parseInstruction(tacLines[i], ins)) {
            reportError(static_cast<int>(i + 1), "malformed TAC instruction: '" + tacLines[i] + "'");
            return false;
        }
        instrs.push_back(move(ins));
    }

    loadSymbolTable(symbols);
    inferTempTypes(instrs);

    ostringstream out;
    out << "/* Generated by Citu v2.0 Target Code Generator */\n";
    out << "#include <stdbool.h>\n";
    out << "#include <stdio.h>\n";
    out << "#include <string.h>\n\n";

    // Emit C struct definitions for banawat types
    for (const StructDef& sd : structOrder_) {
        out << "typedef struct {\n";
        for (size_t i = 0; i < sd.fields.size(); ++i) {
            const string& fName = sd.fields[i].first;
            const string& fType = sd.fields[i].second;
            string slotName = "f" + to_string(i);
            if (fType == "int")         out << "    long long " << slotName << ";";
            else if (fType == "float")  out << "    double " << slotName << ";";
            else if (fType == "bool")   out << "    bool " << slotName << ";";
            else if (fType == "char")   out << "    char " << slotName << ";";
            else if (fType == "string") out << "    char " << slotName << "[256];";
            else                        out << "    Struct_" << fType << " " << slotName << ";";
            out << " /* " << fName << " */\n";
        }
        out << "} Struct_" << sd.name << ";\n\n";
    }

    out << "int main(void) {\n";

    // Declare user variables
    if (!userVarOrder_.empty()) {
        out << "    /* Program variables */\n";
        for (const string& name : userVarOrder_) {
            out << "    " << cDeclFor(varTypes_[name], name) << "\n";
        }
        out << "\n";
    }

    // Declare compiler temporaries
    if (!tempOrder_.empty()) {
        out << "    /* Compiler temporaries */\n";
        for (const string& name : tempOrder_) {
            out << "    " << cDeclFor(varTypes_[name], name) << "\n";
        }
        out << "\n";
    }

    // Lower each TAC instruction 1-to-1
    out << "    /* Lowered Three-Address Code */\n";
    for (const TACInstr& ins : instrs) {
        switch (ins.kind) {
            case Kind::LABEL:
                out << ins.label << ":;\n";
                break;

            case Kind::GOTO:
                out << "    goto " << ins.label << ";\n";
                break;

            case Kind::IF_FALSE:
                out << "    if (!(" << toCExpr(ins.arg1) << ")) goto " << ins.label << ";\n";
                break;

            case Kind::READ: {
                string t = inferOperandType(ins.lhs);
                string dst = toCExpr(ins.lhs);
                if (t == "int") {
                    out << "    scanf(\"%lld\", &" << dst << ");\n";
                } else if (t == "float") {
                    out << "    scanf(\"%lf\", &" << dst << ");\n";
                } else if (t == "char") {
                    out << "    scanf(\" %c\", &" << dst << ");\n";
                } else if (t == "string") {
                    out << "    scanf(\" %255[^\\n]\", " << dst << ");\n";
                } else if (t == "bool") {
                    out << "    { char _b[16] = \"\"; scanf(\"%15s\", _b); "
                        << dst << " = (strcmp(_b, \"true\") == 0 || strcmp(_b, \"1\") == 0); }\n";
                }
                break;
            }

            case Kind::PRINT: {
                string t = inferOperandType(ins.arg1);
                string val = toCExpr(ins.arg1);
                if (t == "int") {
                    out << "    printf(\"%lld\\n\", (long long)(" << val << "));\n";
                } else if (t == "float") {
                    out << "    printf(\"%g\\n\", (double)(" << val << "));\n";
                } else if (t == "bool") {
                    out << "    printf(\"%s\\n\", (" << val << ") ? \"true\" : \"false\");\n";
                } else if (t == "char") {
                    out << "    printf(\"%c\\n\", (char)(" << val << "));\n";
                } else if (t == "string") {
                    out << "    printf(\"%s\\n\", " << val << ");\n";
                }
                break;
            }

            case Kind::COPY: {
                string lhsType = inferOperandType(ins.lhs);
                string dst = toCExpr(ins.lhs);
                string src = toCExpr(ins.arg1);
                if (lhsType == "string") {
                    out << "    snprintf(" << dst << ", sizeof(" << dst << "), \"%s\", " << src << ");\n";
                } else {
                    out << "    " << dst << " = " << src << ";\n";
                }
                break;
            }

            case Kind::BINARY: {
                string lhs = toCExpr(ins.lhs);
                string a   = toCExpr(ins.arg1);
                string b   = toCExpr(ins.arg2);
                string aType = inferOperandType(ins.arg1);
                if (aType == "string" && (ins.op == "==" || ins.op == "!=")) {
                    out << "    " << lhs << " = (strcmp(" << a << ", " << b << ") "
                        << ins.op << " 0);\n";
                } else {
                    out << "    " << lhs << " = " << a << " " << ins.op << " " << b << ";\n";
                }
                break;
            }
        }
    }

    out << "\n    return 0;\n";
    out << "}\n";

    cCode_ = out.str();
    return true;
}

bool TargetCodeGenerator::run(const string& tacPath,
                              const string& tablePath,
                              const string& outPath) {
    vector<string> tacLines;
    if (!readLines(tacPath, tacLines)) {
        reportError(0, "could not read '" + tacPath + "' (run the optimizer or code generator first)");
        return failAndClean(outPath);
    }

    vector<SymbolEntry> symbols;
    if (!FileIO::readSymbolTable(tablePath, symbols)) {
        reportError(0, "could not read '" + tablePath + "' (run the semantic analyzer first)");
        return failAndClean(outPath);
    }

    if (!generate(tacLines, symbols)) {
        return failAndClean(outPath, "Target code generation failed. " + outPath + " was not generated.");
    }

    FileIO::ensureParentDir(outPath);
    ofstream out(outPath);
    if (!out) {
        reportError(0, "could not write '" + outPath + "'");
        return failAndClean(outPath);
    }
    out << cCode_;
    if (!out.good()) {
        reportError(0, "write error for '" + outPath + "'");
        return failAndClean(outPath);
    }

    cout << "Target C code generated successfully. Written to " << outPath << "\n";
    return true;
}

} //namespace citu


int main(int argc, char* argv[]) {
    string tacPath   = (argc >= 2) ? argv[1] : "output/optimized.txt";
    string tablePath = (argc >= 3) ? argv[2] : "output/symbol_table.txt";
    string outPath   = (argc >= 4) ? argv[3] : "output/target.c";

    citu::TargetCodeGenerator targetGen;
    return targetGen.run(tacPath, tablePath, outPath) ? 0 : 1;
}