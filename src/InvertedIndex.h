#ifndef INVERTEDINDEX_H
#define INVERTEDINDEX_H

#include "Document.h"
#include "Posting.h"
#include "robin_hood.h"
#include <string_view>
#include <vector>
#include <utility>
#include <unordered_map>

class InvertedIndex
{
private:
    struct PostingRange
    {
        size_t start;
        size_t len;
    };

    const std::vector<Document>& documents;

    robin_hood::unordered_flat_map<std::string_view, PostingRange> index;
    std::vector<robin_hood::unordered_flat_map<std::string_view, double>> docVectors;
    std::vector<Posting> postingsPool;
    robin_hood::unordered_flat_map<std::string_view, double> idf;

    void compute_idf();
    void precompute_doc_vectors();

    friend class SearchEngine;

public:
    InvertedIndex(const std::vector<Document>& docs);

    double inverse_document_frequency(std::string_view term) const;
    double tf_idf(std::string_view term, size_t docID) const;
    double compute_average_doc_length() const;
    double bm25_score(std::string_view term, size_t docID) const;

    std::pair<const Posting*, size_t> get_postings_range(std::string_view term) const;
    void re_index();

    double k1 = 1.5;
    double b = 0.75;
    double avgdl = 0.0;
};

#endif
