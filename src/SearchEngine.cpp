#include "SearchEngine.h"
#include <algorithm>
#include <cmath>
#include <iostream>
#include <thread>
#include <unordered_map>
#include <vector>

using namespace std;

SearchEngine::SearchEngine(const vector<Document> &docs,
                           const InvertedIndex &idx)
    : documents(docs), index(idx) {
}

void SearchEngine::compute_BM25_scores(const QueryHandler &q) {
  scores.assign(documents.size(), 0.0); // reset scores


  for (const auto &token : q.queryTokens) {
    string_view term = token.text;
    auto [postings, len] = index.get_postings_range(term);
    if (!postings || len == 0)
      continue;

    double idf_val = index.inverse_document_frequency(term);

    for (size_t j = 0; j < len; ++j) {
      size_t docID = postings[j].docID;
      size_t f_td = postings[j].indexes.size(); // term frequency in doc
      size_t docLen = documents[docID].get_size();

      double tf_component =
          (f_td * (index.k1 + 1)) /
          (f_td + index.k1 * (1 - index.b + index.b * (docLen / index.avgdl)));
      scores[docID] += idf_val * tf_component;
    }
  }
}

std::vector<pair<size_t, double>> SearchEngine::get_scores(size_t topK) {
  priority_queue<pair<double, size_t>, vector<pair<double, size_t>>,
                 greater<pair<double, size_t>>>
      heap;

  for (size_t i = 0; i < scores.size(); ++i) {
    if (scores[i] <= 0.0) {
      continue;
    }

    heap.emplace(scores[i], i);

    if (heap.size() > topK) {
      heap.pop();
    }
  }

  vector<pair<size_t, double>> results;
  results.reserve(heap.size());

  while (!heap.empty()) {
    results.emplace_back(heap.top().second, heap.top().first);
    heap.pop();
  }

  reverse(results.begin(), results.end());
  return results;
}

void SearchEngine::print_scores() const {
  static constexpr size_t TOP_K = 5;

  priority_queue<pair<double, size_t>, vector<pair<double, size_t>>,
                 greater<pair<double, size_t>>>
      heap;

  for (size_t i = 0; i < scores.size(); ++i) {
    if (scores[i] <= 0.0) {
      continue;
    }

    heap.emplace(scores[i], i);

    if (heap.size() > TOP_K) {
      heap.pop();
    }
  }

  vector<pair<size_t, double>> results;
  results.reserve(heap.size());

  while (!heap.empty()) {
    results.emplace_back(heap.top().second, heap.top().first);
    heap.pop();
  }

  reverse(results.begin(), results.end());

  for (const auto &entry : results) {
    size_t docID = entry.first;
    double score = entry.second;

    cout << "Document Name: " << documents[docID].getName() << " [ " << docID
         << " ]" << endl;

    cout << "Tokens: " << documents[docID].get_size() << endl;

    cout << "BM25 Score: " << score << "\n\n";
  }
}

bool SearchEngine::phrase_match_in_doc(
    const std::vector<const Posting *> &postings) const {
  if (postings.empty()) {
    return false;
  }

  std::vector<size_t> current = postings[0]->indexes;

  for (size_t t = 1; t < postings.size(); ++t) {
    const std::vector<size_t> &next = postings[t]->indexes;
    std::vector<size_t> newPositions;

    size_t i = 0;
    size_t j = 0;

    while (i < current.size() && j < next.size()) {
      if (current[i] + 1 == next[j]) {
        newPositions.push_back(next[j]);
        i++;
        j++;
      } else if (current[i] + 1 < next[j]) {
        i++;
      } else {
        j++;
      }
    }

    if (newPositions.empty()) {
      return false;
    }

    current = std::move(newPositions);
  }

  return true;
}

void SearchEngine::compute_phrase_filtered_BM25(const QueryHandler &q) {
  scores.assign(documents.size(), 0.0);

  if (q.queryTokens.size() < 2) {
    compute_BM25_scores(q);
    return;
  }

  std::vector<pair<const Posting *, size_t>> ranges;

  for (const auto &token : q.queryTokens) {
    auto r = index.get_postings_range(token.text);
    if (r.first == nullptr) {
      return;
    }
    ranges.push_back(r);
  }

  const Posting *first = ranges[0].first;
  size_t firstLen = ranges[0].second;

  std::vector<size_t> candidateDocs;

  for (size_t i = 0; i < firstLen; ++i) {
    size_t docID = first[i].docID;
    std::vector<const Posting *> perDoc;
    perDoc.push_back(&first[i]);

    bool ok = true;

    for (size_t t = 1; t < ranges.size(); ++t) {
      const Posting *p = ranges[t].first;
      size_t len = ranges[t].second;


      const Posting *found = nullptr;

      auto it = std::lower_bound(
          p, p + len, docID,
          [](const Posting &post, size_t id) { return post.docID < id; });

      if (it != p + len && it->docID == docID) {
        found = &(*it);
      }

      if (found == nullptr) {
        ok = false;
        break;
      }

      perDoc.push_back(found);
    }

    if (ok && phrase_match_in_doc(perDoc)) {
      candidateDocs.push_back(docID);
    }
  }

  for (size_t docID : candidateDocs) {
    double score = 0.0;

    for (const auto &tok : q.queryTokens) {
      score += index.bm25_score(tok.text, docID);
    }

    scores[docID] = score;
  }
}
