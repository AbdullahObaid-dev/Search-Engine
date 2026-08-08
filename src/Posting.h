#ifndef POSTING_H
#define POSTING_H

#include <cstddef>
#include <vector>

struct Posting
{
    size_t docID;
    std::vector<size_t> indexes;

    Posting() = default;
    Posting(size_t id);
};

#endif
