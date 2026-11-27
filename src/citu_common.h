#pragma once

#include <filesystem>
#include <fstream>
#include <iostream>
#include <map>
#include <memory>
#include <sstream>
#include <stack>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

using namespace std;

namespace citu {

// ---------- Shared Compiler Data Structures ----------

struct Token {
    string type;
    string value;
    int line = 0;
};

struct ParseNode {
    string label;   // Non-terminal name, or token.type for leaves
    Token token;    // Populated when isLeaf is true
    bool isLeaf = false;
    vector<unique_ptr<ParseNode>> children;

    static unique_ptr<ParseNode> makeNonTerminal(const string& name) {
        auto node = make_unique<ParseNode>();
        node->label = name;
        node->isLeaf = false;
        return node;
    }

    static unique_ptr<ParseNode> makeLeaf(const Token& tok) {
        auto node = make_unique<ParseNode>();
        node->label = tok.type;
        node->token = tok;
        node->isLeaf = true;
        return node;
    }
};

struct SymbolEntry {
    string kind;      // "struct", "field", or "var"
    string name;
    string dataType;
    string scope;     // "global", struct name, or "karo_N"
    int offset = -1;  // 0-based slot index for fields; -1 serialized as "-"
    int line = 0;
};

struct TraceStep {
    string stackContents;
    string remainingInput;
    string action;
};

// ---------- Shared File I/O Utilities ----------

class FileIO {
public:
    static string trim(const string& s) {
        size_t start = 0;
        while (start < s.size() && (s[start] == ' ' || s[start] == '\t' || s[start] == '\r')) {
            ++start;
        }
        size_t end = s.size();
        while (end > start && (s[end - 1] == ' ' || s[end - 1] == '\t' || s[end - 1] == '\r')) {
            --end;
        }
        return s.substr(start, end - start);
    }

    static bool readFileToString(const string& path, string& out) {
        ifstream fp(path);
        if (!fp) return false;
        ostringstream buffer;
        buffer << fp.rdbuf();
        out = buffer.str();
        return true;
    }

    static void ensureParentDir(const string& path) {
        filesystem::path p(path);
        if (p.has_parent_path() && !p.parent_path().empty()) {
            filesystem::create_directories(p.parent_path());
        }
    }

    static void removeIfExists(const string& path) {
        error_code ec;
        filesystem::remove(path, ec);
    }

    // ---- tokens.txt (TOKEN_TYPE | LEXEME | LINE_NUMBER) ----

    static bool writeTokens(const string& path, const vector<Token>& tokens) {
        ensureParentDir(path);
        ofstream out(path);
        if (!out) return false;
        for (const Token& t : tokens) {
            out << t.type << " | " << t.value << " | " << t.line << "\n";
        }
        return out.good();
    }

    // Splits on first '|' and last '|' so '|' inside string/char literals never breaks parsing.
    static bool readTokens(const string& path, vector<Token>& tokens) {
        tokens.clear();
        ifstream in(path);
        if (!in) return false;

        string lineStr;
        while (getline(in, lineStr)) {
            if (trim(lineStr).empty()) continue;
            size_t firstBar = lineStr.find('|');
            size_t lastBar = lineStr.rfind('|');
            if (firstBar == string::npos || lastBar == firstBar) {
                return false;
            }

            Token tok;
            tok.type = trim(lineStr.substr(0, firstBar));
            string middle = lineStr.substr(firstBar + 1, lastBar - firstBar - 1);
            // Strip the single padding space on each side of '|' without altering internal spaces.
            if (!middle.empty() && middle.front() == ' ') middle.erase(middle.begin());
            if (!middle.empty() && middle.back() == ' ') middle.pop_back();
            tok.value = middle;

            try {
                tok.line = stoi(trim(lineStr.substr(lastBar + 1)));
            } catch (...) {
                return false;
            }
            tokens.push_back(move(tok));
        }
        return true;
    }

    // ---- parse_tree.txt (Depth-prefixed) ----

    static bool writeParseTree(const string& path, const ParseNode& root) {
        ensureParentDir(path);
        ofstream out(path);
        if (!out) return false;
        writeParseNodeRec(out, root, 0);
        return out.good();
    }

    static unique_ptr<ParseNode> readParseTree(const string& path) {
        ifstream in(path);
        if (!in) return nullptr;

        unique_ptr<ParseNode> root;
        stack<pair<int, ParseNode*>> ancestors;

        string lineStr;
        while (getline(in, lineStr)) {
            if (trim(lineStr).empty()) continue;

            size_t firstBar = lineStr.find('|');
            if (firstBar == string::npos) return nullptr;

            int depth = 0;
            try {
                depth = stoi(trim(lineStr.substr(0, firstBar)));
            } catch (...) {
                return nullptr;
            }

            string rest = lineStr.substr(firstBar + 1);
            size_t secondBar = rest.find('|');

            unique_ptr<ParseNode> node;
            if (secondBar == string::npos) {
                node = ParseNode::makeNonTerminal(trim(rest));
            } else {
                size_t lastBar = rest.rfind('|');
                if (lastBar == secondBar) return nullptr;

                Token tok;
                tok.type = trim(rest.substr(0, secondBar));
                string lex = rest.substr(secondBar + 1, lastBar - secondBar - 1);
                if (!lex.empty() && lex.front() == ' ') lex.erase(lex.begin());
                if (!lex.empty() && lex.back() == ' ') lex.pop_back();
                tok.value = lex;
                try {
                    tok.line = stoi(trim(rest.substr(lastBar + 1)));
                } catch (...) {
                    return nullptr;
                }
                node = ParseNode::makeLeaf(tok);
            }

            if (depth == 0) {
                root = move(node);
                while (!ancestors.empty()) ancestors.pop();
                ancestors.push({0, root.get()});
            } else {
                while (!ancestors.empty() && ancestors.top().first >= depth) {
                    ancestors.pop();
                }
                if (ancestors.empty()) return nullptr;
                ParseNode* rawPtr = node.get();
                ancestors.top().second->children.push_back(move(node));
                ancestors.push({depth, rawPtr});
            }
        }
        return root;
    }

    // ---- symbol_table.txt (KIND | NAME | DATA_TYPE | SCOPE | OFFSET | LINE_NUMBER) ----

    static bool writeSymbolTable(const string& path, const vector<SymbolEntry>& entries) {
        ensureParentDir(path);
        ofstream out(path);
        if (!out) return false;
        out << "KIND | NAME | DATA_TYPE | SCOPE | OFFSET | LINE_NUMBER\n";
        for (const SymbolEntry& e : entries) {
            out << e.kind << " | "
                << e.name << " | "
                << e.dataType << " | "
                << e.scope << " | "
                << (e.offset >= 0 ? to_string(e.offset) : "-") << " | "
                << e.line << "\n";
        }
        return out.good();
    }

    static bool readSymbolTable(const string& path, vector<SymbolEntry>& entries) {
        entries.clear();
        ifstream in(path);
        if (!in) return false;

        string lineStr;
        bool isFirstLine = true;
        while (getline(in, lineStr)) {
            if (trim(lineStr).empty()) continue;
            if (isFirstLine) {
                isFirstLine = false;
                if (lineStr.find("KIND") != string::npos &&
                    lineStr.find("OFFSET") != string::npos) {
                    continue; // Skip header row
                }
            }

            vector<string> cols;
            stringstream ss(lineStr);
            string part;
            while (getline(ss, part, '|')) {
                cols.push_back(trim(part));
            }
            if (cols.size() != 6) return false;

            SymbolEntry e;
            e.kind = cols[0];
            e.name = cols[1];
            e.dataType = cols[2];
            e.scope = cols[3];
            try {
                e.offset = (cols[4] == "-") ? -1 : stoi(cols[4]);
                e.line = stoi(cols[5]);
            } catch (...) {
                return false;
            }
            entries.push_back(move(e));
        }
        return true;
    }

private:
    static void writeParseNodeRec(ofstream& out, const ParseNode& node, int depth) {
        if (node.isLeaf) {
            out << depth << " | " << node.token.type << " | "
                << node.token.value << " | " << node.token.line << "\n";
        } else {
            out << depth << " | " << node.label << "\n";
            for (const auto& child : node.children) {
                writeParseNodeRec(out, *child, depth + 1);
            }
        }
    }
};

// ---------- Base Class for All Compiler Stages ----------

class CompilerStage {
public:
    explicit CompilerStage(string stageName) : stageName_(move(stageName)) {}
    virtual ~CompilerStage() = default;

    bool hasErrors() const { return hasError_; }

protected:
    void resetErrors() { hasError_ = false; }

    void reportError(int line, const string& message) {
        if (line > 0) {
            cerr << stageName_ << " error at line " << line << ": " << message << "\n";
        } else {
            cerr << stageName_ << " error: " << message << "\n";
        }
        hasError_ = true;
    }

    // Delete-on-failure contract: remove stale output so downstream stages cannot read it.
    bool failAndClean(const string& outputPath, const string& summary = "") {
        FileIO::removeIfExists(outputPath);
        if (!summary.empty()) {
            cerr << summary << "\n";
        } else {
            cerr << stageName_ << " failed. " << outputPath << " was not generated.\n";
        }
        return false;
    }

private:
    string stageName_;
    bool hasError_ = false;
};

} // namespace citu