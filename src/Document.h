#ifndef DOCUMENT_H
#define DOCUMENT_H

#include <cmath>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

#include "Token.h"

class SearchEngine;

class Document
{
private:
    int id;
    std::string name;
    std::string path;
    std::string buffer;
    std::string rawText;
    std::vector<Token> tokens;
    std::unordered_map<std::string_view, int> frequencies;
    std::unordered_map<std::string_view, double> tf;

    friend class SearchEngine;

    void set_weights();

public:
    Document() = default;
    Document(const std::string& n, const int& i);

    void loadText(std::string&& text);
    void compute_frequencies();
    void setTokens(std::vector<Token>&& tokenset);

    void setRawText(std::string text);
    const std::string& getRawText() const;

    const std::string& getBuffer() const;

    double term_frequency(const std::string_view& s) const;
    double bm25_tf(const std::string_view& term, double avgdl, double k1, double b) const;

    int getID() const;
    int get_size() const;
    void set_path(std::string p);
    std::string getPath() const;

    std::string getName() const;

    const std::unordered_map<std::string_view, double>& get_frequencies() const;
    const std::vector<Token>& view_tokens() const;
};

#endif
