#include "PublicInterface.h"

#include "Parsing.h"
#include <algorithm>
#include <cctype>
#include <filesystem>
#include <iostream>
#include <mutex>
#include <vector>

using namespace std;
namespace fs = std::filesystem;

namespace {
std::string toLowerCopy(std::string s) {
  std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) {
    return static_cast<char>(std::tolower(c));
  });
  return s;
}

std::string escapeHtml(const std::string &s) {
  std::string out;
  out.reserve(s.size());
  for (char c : s) {
    switch (c) {
    case '&':
      out += "&amp;";
      break;
    case '<':
      out += "&lt;";
      break;
    case '>':
      out += "&gt;";
      break;
    default:
      out += c;
      break;
    }
  }
  return out;
}


std::string extractSnippet(const std::string &rawText,
                           const std::vector<Token> &queryTokens,
                           size_t contextChars = 70) {
  if (rawText.empty())
    return {};

  std::string lowerRaw = toLowerCopy(rawText);

  size_t matchPos = std::string::npos;
  size_t matchLen = 0;

  for (const auto &token : queryTokens) {
    std::string needle = toLowerCopy(std::string(token.text));
    if (needle.empty())
      continue;

    size_t pos = lowerRaw.find(needle);
    if (pos != std::string::npos) {
      matchPos = pos;
      matchLen = needle.size();
      break;
    }
  }

  size_t windowStart = 0;
  size_t windowEnd =
      std::min(rawText.size(), static_cast<size_t>(2 * contextChars));

  if (matchPos != std::string::npos) {
    windowStart = (matchPos > contextChars) ? matchPos - contextChars : 0;
    windowEnd = std::min(rawText.size(), matchPos + matchLen + contextChars);
  }

  std::string window = rawText.substr(windowStart, windowEnd - windowStart);

  std::string result;
  if (matchPos != std::string::npos) {
    size_t localMatch = matchPos - windowStart;
    std::string before = window.substr(0, localMatch);
    std::string match = window.substr(localMatch, matchLen);
    std::string after = window.substr(localMatch + matchLen);
    result = escapeHtml(before) + "<b>" + escapeHtml(match) + "</b>" +
             escapeHtml(after);
  } else {
    result = escapeHtml(window);
  }

  if (windowStart > 0)
    result = "\u2026 " + result;
  if (windowEnd < rawText.size())
    result += " \u2026";

  return result;
}
} // namespace

PublicInterface::PublicInterface()
    : searchIndex(documents), engine(documents, searchIndex), nextDocId(0) {}

void PublicInterface::addFolder(const std::string &path) {
  std::unique_lock lock(dataMutex);
  Parsing::parseDocuments(path, documents);
  indexedFolders.insert(path);
}

void PublicInterface::parseAndAddFile(const std::string &path) {
  std::unique_lock lock(dataMutex);
  documents.push_back(
      Parsing::parseSingleFile(path, static_cast<int>(documents.size())));
}

void PublicInterface::reindex() {
  std::unique_lock lock(dataMutex);
  searchIndex.re_index();
}

void PublicInterface::viewFiles() {
}

bool PublicInterface::isFolderIndexed(const std::string &path) const {
  std::shared_lock lock(dataMutex);
  return indexedFolders.find(path) != indexedFolders.end();
}

std::vector<int> PublicInterface::get_names() {
  std::shared_lock lock(dataMutex);
  std::vector<int> ids;
  ids.reserve(documents.size());
  for (const auto &d : documents)
    ids.push_back(d.getID());
  return ids;
}

std::vector<SearchResult> PublicInterface::search(const std::string &query,
                                                  bool phraseSearch,
                                                  size_t maxResults) {
  std::shared_lock lock(dataMutex);

  QueryHandler q(phraseSearch && query.size() >= 2
                     ? query.substr(1, query.size() - 2)
                     : query);

  if (phraseSearch) {
    engine.compute_phrase_filtered_BM25(q);
  } else {
    engine.compute_BM25_scores(q);
  }

  std::vector<std::pair<size_t, double>> results =
      engine.get_scores(maxResults);

  std::vector<SearchResult> final;
  final.reserve(results.size());

  std::transform(
      results.begin(), results.end(), std::back_inserter(final),
      [&](const std::pair<size_t, double> &res) -> SearchResult {
        const auto &doc = documents[res.first];
        SearchResult sr;
        sr.docId = static_cast<int>(res.first);
        sr.name = doc.getName();
        sr.path = doc.getPath();

        sr.size = fs::exists(doc.getPath())
                      ? static_cast<uint64_t>(fs::file_size(doc.getPath()))
                      : 0;
        sr.score = res.second;
        sr.snippet = extractSnippet(doc.getRawText(), q.queryTokens);

        size_t totalEntries = 0;
        for (const auto &token : q.get_tokens()) {
          auto [postings, n] = searchIndex.get_postings_range(token.text);
          if (postings == nullptr)
            continue;

          auto it = std::lower_bound(
              postings, postings + n, res.first,
              [](const Posting &p, size_t docId) { return p.docID < docId; });

          if (it != postings + n && it->docID == res.first) {
            totalEntries += it->indexes.size();
          }
        }
        sr.entries = static_cast<int>(totalEntries);

        return sr;
      });

  return final;
}

void PublicInterface::setBM25Params(double k1, double b) {
  std::unique_lock lock(dataMutex);
  searchIndex.k1 = k1;
  searchIndex.b = b;
}

std::pair<double, double> PublicInterface::getBM25Params() const {
  std::shared_lock lock(dataMutex);
  return {searchIndex.k1, searchIndex.b};
}

const std::vector<Document> &PublicInterface::getDocuments() const {

  return documents;
}
