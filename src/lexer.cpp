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

void Lexer :: scanWord()
{
    size_t start = pos_;
    while(!atEnd() && isWordChar(peek()))
    {
        advance();
    }
    string lexeme= src_.substr(start,pos_-start);
    auto it=KEYWORDS.find(lexeme);
    if (it!=KEYWORDS.end())
    {
        addToken(it->second,lexeme,line_);
    }
    else{
        addToken("IDENTIFIER",lexeme,line_);
    }
}

void Lexer::scanNumber()
{
    size_t start = pos_;
    int startline =line_;
    while (!atEnd() &&  isDigit(peek()))
    {
        advance();
    }
    bool isfloat=false;
    if(peek()=='.' && isDigit(peek(1)))
    {
        isfloat=true;
        advance();
        while(!atEnd() && isDigit(peek()))
        {
            advance();
        }
    }

    if(isWordChar(peek()) || (isfloat && peek()=='.'))
    {
        if (isWordChar(peek()) || (isfloat && peek() == '.')) {
        while (!atEnd() && (isWordChar(peek()) || peek() == '.')) 
        {
            advance();
        }
        reportError(start, "invalid numeric token '" + src_.substr(start, pos_ - start) + "'");
        return;
    }
    }
    addToken(isfloat? "FLOAT_LITERAL": "INT_LITERAL", src_.substr(start,pos_-start),startline);
}

void Lexer::scanString() {
    size_t start = pos_;
    int startLine = line_;
    advance(); // opening '"'

    while (!atEnd() && peek() != '"' && peek() != '\n') 
    {
        advance();
    }

    if (atEnd() || peek() != '"') {
        reportError(startLine, "unterminated string literal");
        return;
    }
    advance(); // closing '"'

    addToken("STRING_LITERAL", src_.substr(start, pos_ - start), startLine);
}
void Lexer::scanChar() {
    size_t start = pos_;
    int startLine = line_;
    advance(); // opening '\''

    if (atEnd() || peek() == '\n') {
        reportError(startLine, "unterminated character literal");
        return;
    }
    if (peek() == '\'') {
        advance();
        reportError(startLine, "empty character literal ''");
        return;
    }

    advance(); // single character
    if (atEnd() || peek() != '\'') {
        while (!atEnd() && peek() != '\'' && peek() != '\n') advance();
        if (peek() == '\'') advance();
        reportError(startLine, "invalid or unterminated character literal '" +
                                   src_.substr(start, pos_ - start) + "'");
        return;
    }
    advance(); // closing '\''

    addToken("CHAR_LITERAL", src_.substr(start, pos_ - start), startLine);
}

void Lexer::scanSymbol() {
    int startLine = line_;


    string two = src_.substr(pos_, 2);
    if (two.size() == 2 && OPERATORS.count(two)) {
        pos_ += 2;
        addToken(OPERATORS.at(two), two, startLine);
        return;
    }

    string one(1, advance());
    if (OPERATORS.count(one))    { addToken(OPERATORS.at(one), one, startLine); return; }
    if (DELIMITERS.count(one)) { addToken(DELIMITERS.at(one), one, startLine); return; }

    if (one == "=") {
        reportError(startLine, "standalone '=' is not valid; use 'meidalo' for assignment");
    } else {
        reportError(startLine, "invalid character '" + one + "'");
    }
}

bool Lexer :: tokenize(const string& source)
{
    resetErrors();
    src_=source;
    pos_=0;
    line_=1;
    tokens_.clear();
    
    while(!atEnd())
    {
        skipWhitespaceAndComments();
        if(atEnd())
        {
            break;
        }
        char c=peek();
        if (isLetter(c))
        {
            scanWord();
        }
        else if(isDigit(c))
        {
            scanNumber();
        }
        else if(c=='"')
        {
            scanString();
        }
        else if(c == '\'')
        {
            scanChar();
        }
        else{
            scanSymbol();
        }
    }
    return !hasErrors();
}
bool Lexer::run(const string& inputFile, const string& outputFile) {
    string source;
    if (!FileIO::readFileToString(inputFile, source)) {
        reportError(0, "could not open source file '" + inputFile + "'");
        return failAndClean(outputFile);
    }

    if (!tokenize(source)) {
        return failAndClean(outputFile);
    }

    if (!FileIO::writeTokens(outputFile, tokens_)) {
        reportError(0, "could not write output file '" + outputFile + "'");
        return failAndClean(outputFile);
    }

    cout << "Tokens written to " << outputFile << "\n";
    return true;
}
}

int main(int argc, char* argv[]) {
    if (argc < 2) {
        cout << "Usage: " << argv[0] << " <file.citu> [output_tokens.txt]\n";
        return 1;
    }

    string inputPath = argv[1];
    string outputPath = (argc >= 3) ? argv[2] : "output/tokens.txt";

    citu::Lexer lexer;
    return lexer.run(inputPath, outputPath) ? 0 : 1;
}