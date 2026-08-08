#ifndef SEARCHENGINE_H
#define SEARCHENGINE_H

#include "Document.h"
#include "InvertedIndex.h"
#include "QueryHandler.h"
#include <algorithm>
#include <cmath>
#include <iostream>
#include <limits>
#include <string>
#include <string_view>
#include <thread>
#include <utility>
#include <vector>

class SearchEngine {
private:
  const std::vector<Document> &documents;
  const InvertedIndex &index;
  bool phrase_match_in_doc(const std::vector<const Posting *> &postings) const;

  std::vector<double> scores;

public:
  SearchEngine(const std::vector<Document> &docs, const InvertedIndex &idx);

  void print_scores() const;
  void compute_BM25_scores(const QueryHandler &q);
  void compute_phrase_filtered_BM25(const QueryHandler &q);


  std::vector<std::pair<size_t, double>>
  get_scores(size_t topK = std::numeric_limits<size_t>::max());
};

#endif
