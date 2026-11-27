#include "citu_common.h"
#include <cctype>

namespace citu {

class Lexer : public CompilerStage {
public:
    Lexer() : CompilerStage("Lexical") {}

    bool tokenize(const string& source);
    bool run(const string& inputFile, const string& outputFile = "output/tokens.txt");
    const vector<Token>& tokens() const { return tokens_; }

private:
    string src_;
    size_t pos_ = 0;
    int line_ = 1;
    vector<Token> tokens_;

    // --- 1. Cursor helpers ---
    bool atEnd() const              {
         return pos_ >= src_.size(); 
        }
    char peek(size_t off = 0) const { 
        return (pos_ + off < src_.size()) ? src_[pos_ + off] : '\0';
     }
    char advance()  {
         char c = src_[pos_++]; if (c == '\n') ++line_; return c; 
        }
    void addToken(
        const string& type, const string& lexeme, int line) {
        tokens_.push_back({type, lexeme, line});
    }

    // --- 2. Character checks ---
    static bool isLetter(char c)   { 
        return isalpha((unsigned char)c);
     }
    static bool isDigit(char c)    {
         return isdigit((unsigned char)c); 
        }
    static bool isSpace(char c)    { 
        return isspace((unsigned char)c); 
    }
    static bool isWordChar(char c) { 
        return isLetter(c) || isDigit(c) || c == '_';
     }

    // --- 3. Lookup tables ---
    inline static const unordered_map<string, string> KEYWORDS = {
        {"shuru", "KEYWORD"}, {"khatam", "KEYWORD"},
        {"int", "DATA_TYPE"}, {"float", "DATA_TYPE"}, {"bool", "DATA_TYPE"},
        {"char", "DATA_TYPE"}, {"string", "DATA_TYPE"},
        {"banawat", "STRUCT"}, {"true", "BOOL_LITERAL"}, {"false", "BOOL_LITERAL"},
        {"agar", "IF"}, {"warna", "ELSE"}, {"jabtak", "WHILE"},
        {"karo", "FOR"}, {"jiswaqttaq", "FOR_COND"},
        {"zaidakaro", "FOR_INC"}, {"kamkaro", "FOR_DEC"},
        {"meidalo", "ASSIGN"}, {"likho", "OUTPUT"}, {"padho", "INPUT"},
    };

    inline static const unordered_map<string, string> OPERATORS = {
        {"+", "PLUS"}, {"-", "MINUS"}, {"*", "MULTIPLY"}, {"/", "DIVIDE"}, {"%", "MODULUS"},
        {"==", "EQUAL"}, {"!=", "NOT_EQUAL"}, {"<", "LESS_THAN"}, {">", "GREATER_THAN"},
        {"<=", "LESS_EQUAL"}, {">=", "GREATER_EQUAL"}, {".", "DOT"},
    };

    inline static const unordered_map<string, string> DELIMITERS = {
        {"(", "LEFT_PAREN"}, {")", "RIGHT_PAREN"}, {"{", "LEFT_BRACE"},
        {"}", "RIGHT_BRACE"}, {",", "COMMA"}, {";", "SEMICOLON"},
    };

    // --- 4. Scanners ---
    void skipWhitespaceAndComments();
    void scanWord();
    void scanNumber();
    void scanString();
    void scanChar();
    void scanSymbol();
};
void Lexer :: skipWhitespaceAndComments(){
    while(!atEnd())
    {
        if(isSpace(peek()))
        {
            advance();
        }
        if(peek()=='#')
        {
            while(!atEnd() && peek()!='\n')
            {
                advance();
            }
        }
        else{
            break;
        }
    }
}

}


int main(){
    
    return 0;

}