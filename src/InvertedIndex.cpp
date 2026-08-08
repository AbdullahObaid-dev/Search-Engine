#include "InvertedIndex.h"
#include <algorithm>
#include <atomic>
#include <cassert>
#include <cmath>
#include <fstream>
#include <thread>
#include <utility>
#include <vector>

using namespace std;

InvertedIndex::InvertedIndex(const vector<Document> &docs) : documents(docs) {

  size_t totalTokens = 0;
  for (const auto &d : documents) {
    totalTokens += d.view_tokens().size();
  }
  postingsPool.reserve(totalTokens);

  size_t numThreads = std::thread::hardware_concurrency();
  if (numThreads == 0) {
    numThreads = 4;
  }

  vector<robin_hood::unordered_flat_map<string_view, vector<Posting>>>
      threadPostings(numThreads);

  atomic<size_t> nextDoc{0};

  auto worker = [&](size_t tid) {
    auto &localMap = threadPostings[tid];
    while (true) {
      size_t docIndex = nextDoc.fetch_add(1);
      if (docIndex >= documents.size())
        break;

      const auto &doc = documents[docIndex];
      const size_t actualDocID = static_cast<size_t>(doc.getID());

      for (const auto &t : doc.view_tokens()) {
        string_view key = t.text;
        auto &plist = localMap[key];
        if (plist.empty() || plist.back().docID != actualDocID) {
          plist.emplace_back(actualDocID);
        }
        plist.back().indexes.push_back(t.TokenIndex);
      }
    }
  };

  vector<thread> threads;
  threads.reserve(numThreads);
  for (size_t t = 0; t < numThreads; ++t) {
    threads.emplace_back(worker, t);
  }
  for (auto &th : threads) {
    th.join();
  }

  vector<string_view> allTerms;
  allTerms.reserve(1024);
  {
    robin_hood::unordered_flat_set<string_view> seen;
    for (size_t t = 0; t < numThreads; ++t) {
      for (auto &kv : threadPostings[t]) {
        if (seen.insert(kv.first).second) {
          allTerms.push_back(kv.first);
        }
      }
    }
  }

  size_t numMergeThreads =
      std::min(numThreads, std::max<size_t>(1, allTerms.size()));
  vector<vector<pair<string_view, vector<Posting>>>> mergeResults(
      numMergeThreads);
  std::atomic<size_t> nextTerm{0};

  auto merger = [&](size_t mTid) {
    auto &myResults = mergeResults[mTid];
    myResults.reserve(allTerms.size() / numMergeThreads + 16);

    while (true) {
      size_t termIndex = nextTerm.fetch_add(1);
      if (termIndex >= allTerms.size())
        break;

      string_view term = allTerms[termIndex];

      size_t totalPostingVecSize = 0;
      for (size_t t = 0; t < numThreads; ++t) {
        auto it = threadPostings[t].find(term);
        if (it != threadPostings[t].end())
          totalPostingVecSize += it->second.size();
      }

      if (totalPostingVecSize == 0)
        continue;

      vector<Posting> merged;
      merged.reserve(totalPostingVecSize);
      for (size_t t = 0; t < numThreads; ++t) {
        auto it = threadPostings[t].find(term);
        if (it != threadPostings[t].end()) {
          merged.insert(merged.end(),
                        std::make_move_iterator(it->second.begin()),
                        std::make_move_iterator(it->second.end()));
        }
      }

      sort(
          merged.begin(), merged.end(),
          [](const Posting &a, const Posting &b) { return a.docID < b.docID; });

      vector<Posting> coalesced;
      coalesced.reserve((merged.size() + 1) / 2);
      for (auto &p : merged) {
        if (coalesced.empty() || coalesced.back().docID != p.docID) {
          coalesced.push_back(std::move(p));
        } else {
          auto &last = coalesced.back();
          last.indexes.insert(last.indexes.end(),
                              std::make_move_iterator(p.indexes.begin()),
                              std::make_move_iterator(p.indexes.end()));
        }
      }

      myResults.emplace_back(term, std::move(coalesced));
    }
  };

  vector<thread> mergeThreads;
  mergeThreads.reserve(numMergeThreads);
  for (size_t m = 0; m < numMergeThreads; ++m) {
    mergeThreads.emplace_back(merger, m);
  }
  for (auto &th : mergeThreads)
    th.join();


  size_t totalPostings = 0;
  size_t totalTerms = 0;
  for (size_t m = 0; m < numMergeThreads; ++m) {
    totalTerms += mergeResults[m].size();
    for (auto &kv : mergeResults[m])
      totalPostings += kv.second.size();
  }

  postingsPool.reserve(std::max(postingsPool.capacity(), totalPostings));

  index.reserve(totalTerms);

  for (size_t m = 0; m < numMergeThreads; ++m) {
    for (auto &kv : mergeResults[m]) {
      string_view term = kv.first;
      auto &coalesced = kv.second;
      size_t startPos = postingsPool.size();
      postingsPool.insert(postingsPool.end(),
                          std::make_move_iterator(coalesced.begin()),
                          std::make_move_iterator(coalesced.end()));
      index.emplace(term, PostingRange{startPos, coalesced.size()});
    }
    mergeResults[m].clear();
    mergeResults[m].shrink_to_fit();
  }
  avgdl = compute_average_doc_length();
  compute_idf();
}

pair<const Posting *, size_t>
InvertedIndex::get_postings_range(string_view term) const {
  auto it = index.find(term);
  if (it == index.end()) {
    return {nullptr, 0};
  }

  const auto &r = it->second;
  return {&postingsPool[r.start], r.len};
}

void InvertedIndex::compute_idf() {
  const double N = static_cast<double>(documents.size());
  idf.clear();
  idf.reserve(index.size());

  for (auto &[term, range] : index) {
    const double n_t = static_cast<double>(range.len);
    idf[term] = log((N - n_t + 0.5) / (n_t + 0.5) + 1.0);
  }
}

void InvertedIndex::precompute_doc_vectors() {
  size_t numThreads = std::thread::hardware_concurrency();
  if (numThreads == 0) {
    numThreads = 4;
  }

  docVectors.clear();
  docVectors.resize(documents.size());

  std::atomic<size_t> nextDoc{0};

  auto worker = [&]() {
    while (true) {
      size_t docID = nextDoc.fetch_add(1, std::memory_order_relaxed);
      if (docID >= documents.size()) {
        break;
      }

      const auto &doc = documents[docID];
      auto &vec = docVectors[docID];

      robin_hood::unordered_flat_map<std::string_view, size_t> freq;
      freq.reserve(doc.view_tokens().size());
      for (const auto &t : doc.view_tokens()) {
        freq[t.text]++;
      }

      vec.reserve(freq.size());
      for (auto &[term, tf] : freq) {
        vec[term] = tf * inverse_document_frequency(term);
      }
    }
  };

  std::vector<std::thread> threads;
  threads.reserve(numThreads);
  for (size_t t = 0; t < numThreads; ++t) {
    threads.emplace_back(worker);
  }

  for (auto &th : threads) {
    th.join();
  }
}

void InvertedIndex::re_index() {
  postingsPool.clear();
  index.clear();

  avgdl = 0.0;

  size_t totalTokens = 0;
  for (const auto &d : documents)
    totalTokens += d.view_tokens().size();
  postingsPool.reserve(totalTokens);

  size_t numThreads = std::thread::hardware_concurrency();
  if (numThreads == 0)
    numThreads = 4;

  vector<robin_hood::unordered_flat_map<string_view, vector<Posting>>>
      threadPostings(numThreads);

  atomic<size_t> nextDoc{0};

  auto worker = [&](size_t tid) {
    auto &localMap = threadPostings[tid];
    while (true) {
      size_t docIndex = nextDoc.fetch_add(1);
      if (docIndex >= documents.size())
        break;

      const auto &doc = documents[docIndex];
      const size_t actualDocID = static_cast<size_t>(doc.getID());

      for (const auto &t : doc.view_tokens()) {
        string_view key = t.text;
        auto &plist = localMap[key];
        if (plist.empty() || plist.back().docID != actualDocID)
          plist.emplace_back(actualDocID);

        plist.back().indexes.push_back(t.TokenIndex);
      }
    }
  };

  vector<thread> threads;
  threads.reserve(numThreads);
  for (size_t t = 0; t < numThreads; ++t)
    threads.emplace_back(worker, t);
  for (auto &th : threads)
    th.join();

  vector<string_view> allTerms;
  allTerms.reserve(1024);
  {
    robin_hood::unordered_flat_set<string_view> seen;
    for (size_t t = 0; t < numThreads; ++t)
      for (auto &kv : threadPostings[t])
        if (seen.insert(kv.first).second)
          allTerms.push_back(kv.first);
  }

  sort(allTerms.begin(), allTerms.end(), [](string_view a, string_view b) {
    return std::lexicographical_compare(a.begin(), a.end(), b.begin(), b.end());
  });

  index.reserve(allTerms.size());
  for (auto term : allTerms) {
    vector<Posting> merged;
    for (size_t t = 0; t < numThreads; ++t) {
      auto it = threadPostings[t].find(term);
      if (it != threadPostings[t].end())
        merged.insert(merged.end(), it->second.begin(), it->second.end());
    }

    sort(merged.begin(), merged.end(),
         [](const Posting &a, const Posting &b) { return a.docID < b.docID; });

    vector<Posting> coalesced;
    for (auto &p : merged) {
      if (coalesced.empty() || coalesced.back().docID != p.docID)
        coalesced.push_back(std::move(p));
      else
        coalesced.back().indexes.insert(coalesced.back().indexes.end(),
                                        p.indexes.begin(), p.indexes.end());
    }

    size_t startPos = postingsPool.size();
    postingsPool.insert(postingsPool.end(),
                        std::make_move_iterator(coalesced.begin()),
                        std::make_move_iterator(coalesced.end()));
    index.emplace(term, PostingRange{startPos, coalesced.size()});
  }

  avgdl = compute_average_doc_length();
  compute_idf();
}

double InvertedIndex::inverse_document_frequency(string_view term) const {
  auto it = idf.find(term);
  return it == idf.end() ? 0.0 : it->second;
}

double InvertedIndex::tf_idf(string_view term, size_t docID) const {
  if (docID >= documents.size()) {
    return 0.0;
  }
  auto it = docVectors[docID].find(term);
  return it == docVectors[docID].end() ? 0.0 : it->second;
}

double InvertedIndex::compute_average_doc_length() const {

  if (documents.empty()) {
    return 0.0;
  }

  double sum = 0.0;
  for (const auto &d : documents)
    sum += d.get_size();
  return sum / documents.size();
}

double InvertedIndex::bm25_score(string_view term, size_t docID) const {
  const auto &doc = documents[docID];
  double f = doc.term_frequency(term);
  double numerator = f * (k1 + 1.0);
  double denominator = f + k1 * (1.0 - b + b * doc.get_size() / avgdl);
  auto idf_it = idf.find(term);
  double idf_val = idf_it != idf.end() ? idf_it->second : 0.0;
  return idf_val * (numerator / denominator);
}
