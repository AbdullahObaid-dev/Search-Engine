#include "Document.h"
using namespace std;

void Document::set_weights()
{
    for (const auto& [term, freq] : frequencies)
    {
        tf[term] = term_frequency(term);
    }
}

Document::Document(const std::string& n, const int& i) : id(i), name(n)
{
}

const std::string& Document::getBuffer() const
{
    return buffer;
}

void Document::loadText(std::string&& text)
{
    buffer = std::move(text);
}

void Document::setRawText(std::string text)
{
    rawText = std::move(text);
}

const std::string& Document::getRawText() const
{
    return rawText;
}

void Document::compute_frequencies()
{
    frequencies.clear();
    tf.clear();

    size_t unique_estimate = std::min(tokens.size() / 4, size_t(50000));

    frequencies.reserve(unique_estimate);
    tf.reserve(unique_estimate);

    if (!tokens.empty())
        for (const auto& t : tokens)
        {
            frequencies[t.text]++;
        }

    set_weights();
}

void Document::set_path(std::string p)
{
    path = p;
}

std::string Document::getPath() const
{
    return path;
}

void Document::setTokens(vector<Token>&& tokenset)
{
    tokens = std::move(tokenset);
}

const std::unordered_map<string_view, double>& Document::get_frequencies() const
{
    return tf;
}

double Document::term_frequency(const string_view& s) const
{
    auto it = frequencies.find(s);
    if (it == frequencies.end())
        return 0;
    return it->second;
}

int Document::get_size() const
{
    return tokens.size();
}
int Document::getID() const
{
    return id;
}

double Document::bm25_tf(const std::string_view& term, double avgdl, double k1, double b) const
{
    auto it = frequencies.find(term);
    if (it == frequencies.end())
    {
        return 0.0;
    }

    double f = it->second;
    double dl = static_cast<double>(tokens.size());
    return (f * (k1 + 1.0)) / (f + k1 * (1.0 - b + b * (dl / avgdl)));
}

std::string Document::getName() const
{
    return name;
}

const vector<Token>& Document::view_tokens() const
{
    return tokens;
}
