#ifndef PUBLIC_INTERFACE_H
#define PUBLIC_INTERFACE_H

#include "Document.h"
#include "InvertedIndex.h"
#include "SearchEngine.h"
#include "Token.h"
#include <limits>
#include <shared_mutex>
#include <string>
#include <unordered_set>
#include <vector>

struct SearchResult {
  int docId;
  std::string name;
  std::string path;
  int entries;
  uint64_t size;
  double score;


  std::string snippet;
};

class PublicInterface {
private:
  std::vector<Document> documents;
  InvertedIndex searchIndex;
  SearchEngine engine;
  std::unordered_set<std::string> indexedFolders;


  mutable std::shared_mutex dataMutex;

  int nextDocId;

public:
  PublicInterface();

  void parseAndAddFile(const std::string &path);

  void viewFiles();
  bool isFolderIndexed(const std::string &path) const;
  std::vector<int> get_names();
  void addFolder(const std::string &folderPath);

  void reindex();

  std::vector<SearchResult>
  search(const std::string &query, bool phraseSearch,
         size_t maxResults = std::numeric_limits<size_t>::max());

  void setBM25Params(double k1, double b);
  std::pair<double, double> getBM25Params() const;

  const std::vector<Document> &getDocuments() const;
};

#endif
