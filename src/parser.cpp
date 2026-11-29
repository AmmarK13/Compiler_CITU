#include "citu_common.h"
#include <set>

namespace citu {

class LL1Parser : public CompilerStage {
public:
    LL1Parser();

    bool parse(vector<Token> tokens);
    bool run(const string& tokensPath = "output/tokens.txt",
             const string& treePath   = "output/parse_tree.txt",
             bool verbose             = false);

    const ParseNode* parseTree() const { return root_.get(); }

    void printGrammarAndSets() const;
    void printTable() const;
    void printTrace() const;

private:
    inline static const string START_SYMBOL = "PROGRAM";

    inline static const vector<string> NONTERMINAL_ORDER = {
        "PROGRAM", "STATEMENT_LIST", "STATEMENT_LIST_TAIL", "STATEMENT",
        "STRUCT_DEF", "FIELD_LIST", "FIELD_LIST_TAIL", "FIELD_DECL",
        "BUILTIN_DECL", "BUILTIN_TYPE", "DATA_TYPE", "ID_STMT_TAIL",
        "IDENTIFIER_LIST", "IDENTIFIER_LIST_TAIL",
        "INPUT_STATEMENT", "OUTPUT_STATEMENT",
        "IF_STATEMENT", "ELSE_PART", "WHILE_STATEMENT",
        "FOR_STATEMENT", "FOR_INIT", "FOR_CONDITION", "FOR_UPDATE",
        "BLOCK", "CONDITION", "CONDITION_TAIL", "RELATIONAL_OPERATOR",
        "EXPRESSION", "EXPRESSION_TAIL", "TERM", "TERM_TAIL",
        "FACTOR", "VARIABLE", "VARIABLE_TAIL",
    };

    inline static const map<string, vector<vector<string>>> GRAMMAR = {
        {"PROGRAM",              {{"shuru", "STATEMENT_LIST", "khatam"}}},
        {"STATEMENT_LIST",       {{"STATEMENT", "STATEMENT_LIST_TAIL"}}},
        {"STATEMENT_LIST_TAIL",  {{"STATEMENT", "STATEMENT_LIST_TAIL"}, {}}},
        {"STATEMENT",            {{"STRUCT_DEF"}, {"BUILTIN_DECL"}, {"INPUT_STATEMENT"},
                                  {"OUTPUT_STATEMENT"}, {"IF_STATEMENT"}, {"WHILE_STATEMENT"},
                                  {"FOR_STATEMENT"}, {"IDENTIFIER", "ID_STMT_TAIL"}}},

        {"STRUCT_DEF",           {{"banawat", "IDENTIFIER", "{", "FIELD_LIST", "}"}}},
        {"FIELD_LIST",           {{"FIELD_DECL", "FIELD_LIST_TAIL"}}},
        {"FIELD_LIST_TAIL",      {{"FIELD_DECL", "FIELD_LIST_TAIL"}, {}}},
        {"FIELD_DECL",           {{"DATA_TYPE", "IDENTIFIER_LIST", ";"}}},

        {"BUILTIN_DECL",         {{"BUILTIN_TYPE", "IDENTIFIER_LIST", ";"}}},
        {"BUILTIN_TYPE",         {{"int"}, {"float"}, {"bool"}, {"char"}, {"string"}}},
        {"DATA_TYPE",            {{"BUILTIN_TYPE"}, {"IDENTIFIER"}}},

        {"ID_STMT_TAIL",         {{"IDENTIFIER", "IDENTIFIER_LIST_TAIL", ";"},
                                  {"VARIABLE_TAIL", "meidalo", "EXPRESSION", ";"}}},
        {"IDENTIFIER_LIST",      {{"IDENTIFIER", "IDENTIFIER_LIST_TAIL"}}},
        {"IDENTIFIER_LIST_TAIL", {{",", "IDENTIFIER", "IDENTIFIER_LIST_TAIL"}, {}}},

        {"INPUT_STATEMENT",      {{"padho", "(", "VARIABLE", ")", ";"}}},
        {"OUTPUT_STATEMENT",     {{"likho", "(", "EXPRESSION", ")", ";"}}},

        {"IF_STATEMENT",         {{"agar", "(", "CONDITION", ")", "BLOCK", "ELSE_PART"}}},
        {"ELSE_PART",            {{"warna", "BLOCK"}, {}}},
        {"WHILE_STATEMENT",      {{"jabtak", "(", "CONDITION", ")", "BLOCK"}}},

        {"FOR_STATEMENT",        {{"karo", "(", "FOR_INIT", ";", "jiswaqttaq",
                                   "FOR_CONDITION", ";", "FOR_UPDATE", ")", "BLOCK"}}},
        {"FOR_INIT",             {{"DATA_TYPE", "IDENTIFIER", "meidalo", "EXPRESSION"}}},
        {"FOR_CONDITION",        {{"IDENTIFIER", "RELATIONAL_OPERATOR", "EXPRESSION"}}},
        {"FOR_UPDATE",           {{"zaidakaro"}, {"kamkaro"}}},

        {"BLOCK",                {{"{", "STATEMENT_LIST", "}"}}},

        {"CONDITION",            {{"EXPRESSION", "CONDITION_TAIL"}}},
        {"CONDITION_TAIL",       {{"RELATIONAL_OPERATOR", "EXPRESSION"}, {}}},
        {"RELATIONAL_OPERATOR",  {{"=="}, {"!="}, {"<"}, {">"}, {"<="}, {">="}}},

        {"EXPRESSION",           {{"TERM", "EXPRESSION_TAIL"}}},
        {"EXPRESSION_TAIL",      {{"+", "TERM", "EXPRESSION_TAIL"},
                                  {"-", "TERM", "EXPRESSION_TAIL"}, {}}},
        {"TERM",                 {{"FACTOR", "TERM_TAIL"}}},
        {"TERM_TAIL",            {{"*", "FACTOR", "TERM_TAIL"},
                                  {"/", "FACTOR", "TERM_TAIL"},
                                  {"%", "FACTOR", "TERM_TAIL"}, {}}},

        {"FACTOR",               {{"VARIABLE"}, {"INT_LITERAL"}, {"FLOAT_LITERAL"},
                                  {"BOOL_LITERAL"}, {"CHAR_LITERAL"}, {"STRING_LITERAL"},
                                  {"(", "EXPRESSION", ")"}}},
        {"VARIABLE",             {{"IDENTIFIER", "VARIABLE_TAIL"}}},
        {"VARIABLE_TAIL",        {{".", "IDENTIFIER", "VARIABLE_TAIL"}, {}}},
    };

    set<string> nullable_;
    map<string, set<string>> first_, follow_;
    map<pair<string, string>, vector<string>> parsingTable_;
    vector<TraceStep> trace_;
    unique_ptr<ParseNode> root_;

    // --- Table construction ---
    void computeFirstAndNullable();
    void computeFollow();
    void buildParsingTable();
    void addTableEntry(const string& nt, const string& terminal, const vector<string>& rhs);

    // --- Helpers ---
    static bool isNonterminal(const string& sym) {
         return GRAMMAR.count(sym) != 0;
         }
    static bool isTerminal(const string& sym)    { 
        return !isNonterminal(sym); 
    }
    static bool addAll(set<string>& target, const set<string>& source);
    static string terminalOf(const Token& token);
    static string productionText(const string& lhs, const vector<string>& rhs);
    static string describe(const Token& token);
    static string stackToString(stack<string> s);
    static string remainingText(const vector<Token>& tokens, size_t from, size_t maxShown = 6);

    set<string> firstOf(const vector<string>& seq, bool& canBeEmpty) const;
    string expectedFor(const string& nt) const;
};
LL1Parser::LL1Parser() : CompilerStage("Syntax") {
    for (const string& nt : NONTERMINAL_ORDER) {
        first_[nt];
        follow_[nt];
    }
    computeFirstAndNullable();
    computeFollow();
    buildParsingTable();
}
void LL1Parser::computeFirstAndNullable() {
    bool changed = true;

    while (changed) {
        changed = false;

        for (const auto& [lhs, productions] : GRAMMAR) {
            for (const auto& rhs : productions) {
                bool canBeEmpty = true;

                for (const string& symbol : rhs) {
                    // Case 1: Symbol is a terminal
                    if (isTerminal(symbol)) {
                        if (first_[lhs].insert(symbol).second) { //inserts symbol in the first set of the non terminal
                            changed = true;
                        }
                        canBeEmpty = false;
                        break;
                    }

                    // Case 2: Symbol is a non-terminal
                    for (const string& terminal : first_[symbol]) { //copy all the first of the non_terminal
                        if (first_[lhs].insert(terminal).second) {
                            changed = true;
                        }
                    }

                    // If this non-terminal cannot be empty, stop
                    if (nullable_.find(symbol) == nullable_.end()) {
                        canBeEmpty = false;
                        break;
                    }
                }

                // Entire RHS can produce epsilon
                if (canBeEmpty) {
                    if (nullable_.insert(lhs).second) {
                        changed = true;
                    }
                }
            }
        }
    }
}

void LL1Parser::computeFollow() {

    // Add $ to FOLLOW of the start symbol
    follow_[START_SYMBOL].insert("$");

    bool changed = true;

    while (changed) {

        changed = false;

        // Go through every production A -> RHS
        for (const auto& [lhs, alternatives] : GRAMMAR) {

            for (const auto& rhs : alternatives) {

                // Examine every position in RHS
                for (size_t i = 0; i < rhs.size(); i++) {

                    string B = rhs[i];

                    // Skip if B is not a non-terminal
                    if (!isNonterminal(B)) {
                        continue;
                    }

                    // Get everything after B
                    vector<string> suffix(
                        rhs.begin() + i + 1,
                        rhs.end()
                    );

                    bool suffixCanBeEmpty = false;

                    // Add FIRST(suffix) to FOLLOW(B)
                    set<string> suffixFirst = firstOf(suffix, suffixCanBeEmpty);

                    for (const string& terminal : suffixFirst) {

                        if (follow_[B].insert(terminal).second) {
                            changed = true;
                        }
                    }

                    // If suffix can be empty, add FOLLOW(A) to FOLLOW(B)
                    if (suffixCanBeEmpty) {

                        for (const string& terminal : follow_[lhs]) {

                            if (follow_[B].insert(terminal).second) {
                                changed = true;
                            }
                        }
                    }
                }
            }
        }
    }
}

void LL1Parser::buildParsingTable() {

    // Go through every production A -> RHS
    for (const auto& [lhs, alternatives] : GRAMMAR) {

        for (const auto& rhs : alternatives) {

            bool canBeEmpty = false;

            // Calculate FIRST(RHS)
            set<string> firstSet = firstOf(rhs, canBeEmpty);

            // Add production under every terminal in FIRST(RHS)
            for (const string& terminal : firstSet) {

                addTableEntry(lhs, terminal, rhs);
            }

            // If RHS can produce epsilon, use FOLLOW(LHS)
            if (canBeEmpty) {

                for (const string& terminal : follow_[lhs]) {

                    addTableEntry(lhs, terminal, rhs);
                }
            }
        }
    }
}
void LL1Parser::addTableEntry(const string& nt, const string& terminal, const vector<string>& rhs) {
    auto [it, inserted] = parsingTable_.emplace(make_pair(nt, terminal), rhs);
    if (!inserted && it->second != rhs) {
        reportError(0, "grammar is not LL(1): conflict in [" + nt + ", " + terminal + "]");
    }
}

// ---------- Helpers ----------

bool LL1Parser::addAll(set<string>& target, const set<string>& source) {
    size_t before = target.size();
    target.insert(source.begin(), source.end());
    return target.size() != before;
}

string LL1Parser::terminalOf(const Token& token) {
    if (token.type == "IDENTIFIER"   || token.type == "INT_LITERAL"  ||
        token.type == "FLOAT_LITERAL"|| token.type == "BOOL_LITERAL" ||
        token.type == "CHAR_LITERAL" || token.type == "STRING_LITERAL") {
        return token.type;
    }
    return token.value;
}

string LL1Parser::productionText(const string& lhs, const vector<string>& rhs) {
    if (rhs.empty()) return lhs + " -> EPSILON";
    string out = lhs + " ->";
    for (const string& sym : rhs) out += " " + sym;
    return out;
}

string LL1Parser::describe(const Token& token) {
    return token.value == "$" ? "end of input" : "'" + token.value + "'";
}

string LL1Parser::stackToString(stack<string> s) {
    vector<string> items;
    while (!s.empty()) { items.push_back(s.top()); s.pop(); }
    string out;
    for (auto it = items.rbegin(); it != items.rend(); ++it) out += *it + ' ';
    return out;
}

string LL1Parser::remainingText(const vector<Token>& tokens, size_t from, size_t maxShown) {
    string out;
    for (size_t i = from; i < tokens.size() && i < from + maxShown; ++i) {
        out += tokens[i].value + ' ';
    }
    if (tokens.size() > from + maxShown) out += "...";
    return out;
}

set<string> LL1Parser::firstOf(const vector<string>& seq, bool& canBeEmpty) const {
    set<string> result;
    canBeEmpty = true;
    for (const string& sym : seq) {
        if (isTerminal(sym)) {
            result.insert(sym);
            canBeEmpty = false;
            return result;
        }
        const auto& f = first_.at(sym);
        result.insert(f.begin(), f.end());
        if (!nullable_.count(sym)) {
            canBeEmpty = false;
            return result;
        }
    }
    return result;
}

string LL1Parser::expectedFor(const string& nt) const {
    string out;
    for (const auto& [key, rhs] : parsingTable_) {
        if (key.first == nt) out += (out.empty() ? "" : ", ") + key.second;
    }
    return out;
}

bool LL1Parser::parse(vector<Token> tokens) {
    if (hasErrors()) return false; // Grammar itself had an LL(1) conflict.
    trace_.clear();
    root_.reset();

    int endLine = tokens.empty() ? 1 : tokens.back().line;
    tokens.push_back({"END", "$", endLine});

    root_ = ParseNode::makeNonTerminal(START_SYMBOL);
    stack<string> parseStack;
    stack<ParseNode*> nodeStack;

    parseStack.push("$");
    nodeStack.push(nullptr);
    parseStack.push(START_SYMBOL);
    nodeStack.push(root_.get());

    size_t idx = 0;
    while (!parseStack.empty()) {
        string top = parseStack.top();
        ParseNode* node = nodeStack.top();
        const Token& current = tokens[idx];
        string lookahead = terminalOf(current);
        string stackText = stackToString(parseStack);
        string inputText = remainingText(tokens, idx);

        if (isTerminal(top)) {
            if (top != lookahead) {
                string msg = "expected " + (top == "$" ? string("end of input") : "'" + top + "'") +
                             " but found " + describe(current);
                trace_.push_back({stackText, inputText, "ERROR: " + msg});
                reportError(current.line, msg);
                return false;
            }
            trace_.push_back({stackText, inputText, top == "$" ? "accept" : "match " + current.value});
            if (node) {
                node->isLeaf = true;
                node->label = current.type;
                node->token = current;
            }
            parseStack.pop();
            nodeStack.pop();
            ++idx;
            continue;
        }

        auto it = parsingTable_.find({top, lookahead});
        if (it == parsingTable_.end()) {
            string msg = "unexpected " + describe(current) +
                         " (expected one of: " + expectedFor(top) + ")";
            trace_.push_back({stackText, inputText, "ERROR: " + msg});
            reportError(current.line, msg);
            return false;
        }

        const vector<string>& rhs = it->second;
        trace_.push_back({stackText, inputText, productionText(top, rhs)});
        parseStack.pop();
        nodeStack.pop();

        if (rhs.empty()) {
            node->children.push_back(ParseNode::makeNonTerminal("EPSILON"));
            continue;
        }

        vector<ParseNode*> kids;
        kids.reserve(rhs.size());
        for (const string& sym : rhs) {
            auto child = ParseNode::makeNonTerminal(sym);
            kids.push_back(child.get());
            node->children.push_back(move(child));
        }
        for (size_t i = rhs.size(); i-- > 0;) {
            parseStack.push(rhs[i]);
            nodeStack.push(kids[i]);
        }
    }
    return true;
}

bool LL1Parser::run(const string& tokensPath, const string& treePath, bool verbose) {
    if (hasErrors()) {
        return failAndClean(treePath);
    }
    if (verbose) {
        printGrammarAndSets();
        printTable();
    }

    vector<Token> tokens;
    if (!FileIO::readTokens(tokensPath, tokens)) {
        reportError(0, "could not read '" + tokensPath + "' (run the lexer first)");
        return failAndClean(treePath);
    }

    bool accepted = parse(move(tokens));
    if (verbose) printTrace();

    if (!accepted) {
        return failAndClean(treePath, "Rejected: invalid Citu program. " + treePath + " was not generated.");
    }

    if (!FileIO::writeParseTree(treePath, *root_)) {
        reportError(0, "could not write '" + treePath + "'");
        return failAndClean(treePath);
    }

    cout << "Accepted: valid Citu program. Parse tree written to " << treePath << "\n";
    return true;
}
// ---------- Debug Printers ----------

void LL1Parser::printGrammarAndSets() const {
    cout << "GRAMMAR\n";
    int num = 1;
    for (const string& nt : NONTERMINAL_ORDER) {
        for (const vector<string>& rhs : GRAMMAR.at(nt)) {
            cout << (num < 10 ? " " : "") << num << ". " << productionText(nt, rhs) << '\n';
            ++num;
        }
    }

    auto join = [](const set<string>& items, const string& extra = "") {
        string out;
        for (const string& t : items) out += (out.empty() ? "" : ", ") + t;
        if (!extra.empty()) out += (out.empty() ? "" : ", ") + extra;
        return out;
    };

    cout << "\nFIRST / FOLLOW\n";
    for (const string& nt : NONTERMINAL_ORDER) {
        cout << nt << "  FIRST = { " << join(first_.at(nt), nullable_.count(nt) ? "EPSILON" : "")
             << " }  FOLLOW = { " << join(follow_.at(nt)) << " }\n";
    }
}

void LL1Parser::printTable() const {
    cout << "\nPARSING TABLE ([nonterminal, lookahead] -> production)\n";
    for (const string& nt : NONTERMINAL_ORDER) {
        for (const auto& [key, rhs] : parsingTable_) {
            if (key.first == nt) {
                cout << "[" << nt << ", " << key.second << "]  " << productionText(nt, rhs) << '\n';
            }
        }
    }
}

void LL1Parser::printTrace() const {
    cout << "\nPARSING TRACE (stack top is on the right)\n";
    cout << "STEP | STACK | INPUT | ACTION\n";
    for (size_t i = 0; i < trace_.size(); ++i) {
        cout << i + 1 << " | " << trace_[i].stackContents << "| "
             << trace_[i].remainingInput << "| " << trace_[i].action << '\n';
    }
}


}


int main(int argc, char* argv[]) {
    string tokensPath = "output/tokens.txt";
    string treePath   = "output/parse_tree.txt";
    bool verbose      = false;

    vector<string> positional;
    for (int i = 1; i < argc; ++i) {
        string arg = argv[i];
        if (arg == "--verbose" || arg == "-v") verbose = true;
        else positional.push_back(arg);
    }
    if (positional.size() >= 1) tokensPath = positional[0];
    if (positional.size() >= 2) treePath   = positional[1];

    citu::LL1Parser parser;
    return parser.run(tokensPath, treePath, verbose) ? 0 : 1;
}