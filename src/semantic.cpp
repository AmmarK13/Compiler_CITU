// Citu semantic analyzer.
// Reads output/parse_tree.txt (written by the parser) and output/tokens.txt
// (for source line numbers), checks the meaning of the program, and writes the
// symbol table to output/symbol_table.txt:
//     NAME | DATA_TYPE | SCOPE | LINE_NUMBER
// Checks performed:
//   - use of undeclared variables
//   - duplicate variable declarations
// Build: g++ -std=c++17 -o semantic semantic.cpp
// Run:   ./semantic


//STALE COMMENTS AND BAD SEMATNTIC CODE REWRITE FROM SCRATCH 
#include <algorithm>
#include <deque>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <map>
#include <string>
#include <vector>

using namespace std;

// ---------- Data structures (Data_Structures documentation, section 8.1) ----------

struct Token {
    string type;
    string value;
    int line;
};

struct Symbol {
    string name;
    string dataType;
    string scope;
    int line;  // declaration line
};

struct TreeNode {
    string text;
    vector<TreeNode*> children;
    int line = 0;  // source line, set for leaves only
};

// ---------- Reading tokens.txt ----------
// Each line is: TOKEN_TYPE | LEXEME | LINE_NUMBER (the lexeme may contain " | ").

bool readTokens(const string& path, vector<Token>& tokens) {
    ifstream in(path);
    if (!in) {
        cerr << "Could not open " << path << ". Run the lexer first.\n";
        return false;
    }
    string text;
    int lineNo = 0;
    while (getline(in, text)) {
        ++lineNo;
        if (text.empty()) continue;
        size_t first = text.find(" | "), last = text.rfind(" | ");
        if (first == string::npos || first == last) {
            cerr << path << ":" << lineNo << ": malformed token line\n";
            return false;
        }
        try {
            tokens.push_back({text.substr(0, first),
                              text.substr(first + 3, last - first - 3),
                              stoi(text.substr(last + 3))});
        } catch (...) {
            cerr << path << ":" << lineNo << ": invalid line number\n";
            return false;
        }
    }
    return true;
}

// ---------- Reading parse_tree.txt ----------
// The root is the first line; every other line is indented by 4 spaces per
// level below the root's children and starts with "|-- ".

bool readParseTree(const string& path, deque<TreeNode>& pool, TreeNode*& root) {
    ifstream in(path);
    if (!in) {
        cerr << "Could not open " << path << ". Run the parser first.\n";
        return false;
    }
    string text;
    int lineNo = 0;
    vector<TreeNode*> lastAtDepth;  // lastAtDepth[d] = most recent node at depth d
    root = nullptr;

    while (getline(in, text)) {
        ++lineNo;
        if (text.empty()) continue;

        if (!root) {
            pool.push_back({text, {}, 0});
            root = &pool.back();
            continue;
        }
        size_t spaces = text.find_first_not_of(' ');
        if (spaces == string::npos || spaces % 4 != 0 || text.compare(spaces, 4, "|-- ") != 0) {
            cerr << path << ":" << lineNo << ": malformed parse tree line\n";
            return false;
        }
        size_t depth = spaces / 4;
        if (depth > lastAtDepth.size()) {
            cerr << path << ":" << lineNo << ": bad indentation\n";
            return false;
        }
        TreeNode* parent = depth == 0 ? root : lastAtDepth[depth - 1];
        pool.push_back({text.substr(spaces + 4), {}, 0});
        TreeNode* node = &pool.back();
        parent->children.push_back(node);
        lastAtDepth.resize(depth);
        lastAtDepth.push_back(node);
    }
    if (!root) {
        cerr << path << " is empty.\n";
        return false;
    }
    return true;
}

// The leaves of the parse tree, read left to right, are exactly the tokens of
// the program, so each leaf takes its line number from the matching token.
bool assignLines(TreeNode* node, const vector<Token>& tokens, size_t& next) {
    if (node->children.empty()) {
        if (next >= tokens.size() || tokens[next].value != node->text) return false;
        node->line = tokens[next++].line;
        return true;
    }
    for (TreeNode* child : node->children)
        if (!assignLines(child, tokens, next)) return false;
    return true;
}

// ---------- Semantic analysis ----------

class SemanticAnalyzer {
    map<string, Symbol> symbolTable;
    vector<string> declarationOrder;  // keeps declaration order for the output file
    vector<string> errors;

    void error(int line, const string& message) {
        errors.push_back("Semantic error at line " + to_string(line) + ": " + message);
    }

    void declare(const string& name, int line) {
        auto it = symbolTable.find(name);
        if (it != symbolTable.end()) {
            error(line, "duplicate declaration of '" + name + "' (first declared at line " +
                        to_string(it->second.line) + ")");
            return;
        }
        // Citu has a single global scope and a single data type, int.
        symbolTable[name] = {name, "int", "global", line};
        declarationOrder.push_back(name);
    }

    void use(const string& name, int line) {
        if (!symbolTable.count(name)) error(line, "use of undeclared variable '" + name + "'");
    }

public:
    // Walks the tree in source order, so a variable must be declared before it is used.
    void analyze(const TreeNode* node) {
        if (node->children.empty()) return;

        if (node->text == "DECLARATION") {
            // DECLARATION: int, IDENTIFIER_LIST (names separated by ","), ;
            for (const TreeNode* child : node->children) {
                if (child->text != "IDENTIFIER_LIST") continue;
                for (const TreeNode* name : child->children)
                    if (name->text != ",") declare(name->text, name->line);
            }
            return;
        }
        if (node->text == "IDENTIFIER" && node->children.size() == 1) {
            // An identifier used in padho, an assignment, a condition or an expression.
            use(node->children[0]->text, node->children[0]->line);
            return;
        }
        for (const TreeNode* child : node->children) analyze(child);
    }

    bool ok() const { return errors.empty(); }

    void printErrors() const {
        for (const string& e : errors) cerr << e << "\n";
    }

    bool writeSymbolTable(const string& path) const {
        size_t nameWidth = 4;  // width of the header "NAME"
        for (const string& name : declarationOrder) nameWidth = max(nameWidth, name.size());

        ofstream out(path);
        if (!out) return false;
        out << "NAME | DATA_TYPE | SCOPE | LINE_NUMBER\n";
        for (const string& name : declarationOrder) {
            const Symbol& s = symbolTable.at(name);
            out << left << setw(nameWidth) << s.name << " | " << setw(9) << s.dataType << " | "
                << s.scope << " | " << s.line << "\n";
        }
        return true;
    }

    void printSymbolTable() const {
        cout << "SYMBOL TABLE\n";
        cout << "NAME | DATA_TYPE | SCOPE | LINE_NUMBER\n";
        for (const string& name : declarationOrder) {
            const Symbol& s = symbolTable.at(name);
            cout << s.name << " | " << s.dataType << " | " << s.scope << " | " << s.line << "\n";
        }
    }
};

int main() {
    const string treePath = "output/parse_tree.txt";
    const string tokensPath = "output/tokens.txt";
    const string tablePath = "output/symbol_table.txt";

    deque<TreeNode> pool;
    TreeNode* root = nullptr;
    vector<Token> tokens;
    if (!readParseTree(treePath, pool, root) || !readTokens(tokensPath, tokens)) return 1;

    size_t next = 0;
    if (!assignLines(root, tokens, next) || next != tokens.size()) {
        cerr << treePath << " does not match " << tokensPath
             << ". Run the lexer and the parser again.\n";
        return 1;
    }

    SemanticAnalyzer analyzer;
    analyzer.analyze(root);

    filesystem::create_directories("output");
    if (!analyzer.ok()) {
        // Remove any older symbol table so later stages cannot read stale output.
        filesystem::remove(tablePath);
        analyzer.printErrors();
        cerr << "Semantic analysis failed. " << tablePath << " was not generated.\n";
        return 1;
    }

    analyzer.printSymbolTable();
    if (!analyzer.writeSymbolTable(tablePath)) {
        cerr << "Could not open output file: " << tablePath << "\n";
        return 1;
    }
    cout << "\nSemantic analysis passed. Symbol table written to " << tablePath << "\n";
    return 0;
}
