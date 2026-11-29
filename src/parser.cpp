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
    static bool isNonterminal(const string& sym) { return GRAMMAR.count(sym) != 0; }
    static bool addAll(set<string>& target, const set<string>& source);
    static string terminalOf(const Token& token);
    static string productionText(const string& lhs, const vector<string>& rhs);
    static string describe(const Token& token);
    static string stackToString(stack<string> s);
    static string remainingText(const vector<Token>& tokens, size_t from, size_t maxShown = 6);

    set<string> firstOf(const vector<string>& seq, bool& canBeEmpty) const;
    string expectedFor(const string& nt) const;
};
