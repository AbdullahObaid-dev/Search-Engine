#ifndef PARSING_H
#define PARSING_H

#include <array>
#include <atomic>
#include <cctype>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <mutex>
#include <string>
#include <string_view>
#include <thread>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#include "Document.h"
#include "Token.h"

namespace fs = std::filesystem;

class QueryHandler;
class Document;

class Parsing {
private:
  static std::unordered_set<std::string_view> stopwords;
  static std::string stopwordsBuffer;

  static std::string_view preprocess_inplace(char *data, size_t &len);
  static void tokenize_inplace(std::string_view line, size_t lineNumber,
                               int &tokenIndex, std::vector<Token> &tokens);

  static void loadStopwords(const std::string &filePath);

public:
  friend class QueryHandler;

  static void initialize_stopwords(const std::string &filePath);
  static void parseDocuments(const fs::path &location,
                             std::vector<Document> &documents);
  static Document parseSingleFile(const fs::path &file, int docID);
};

#endif
