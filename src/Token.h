#pragma once

#include <iostream>
#include <string_view>

struct Token
{
    std::string_view text;
    size_t lineNumber;
    size_t charIndex;
    int TokenIndex;

    Token(std::string_view t, size_t l, size_t c, int i);

    friend std::ostream& operator<<(std::ostream& os, const Token& t);
};
