#include "Token.h"

using namespace std;

Token::Token(string_view t, size_t l, size_t c, int i) : text(t), lineNumber(l), charIndex(c), TokenIndex(i)
{
}

ostream& operator<<(ostream& os, const Token& t)
{
    os << "Token: " << t.text << endl;
    os << "Line: " << t.lineNumber << endl;
    os << "Char: " << t.charIndex << endl;
    os << "TokenIndex: " << t.TokenIndex << endl;
    return os;
}
