#include "QueryHandler.h"
#include "Parsing.h"
#include <cmath>
#include <string_view>
#include <unordered_map>

using namespace std;

QueryHandler::QueryHandler(const string &query) : normalizedQuery(query) {
  size_t len = normalizedQuery.size();
  string_view processed =
      Parsing::preprocess_inplace(normalizedQuery.data(), len);

  int tokenIndex = -1;
  Parsing::tokenize_inplace(processed, 0, tokenIndex, queryTokens);
}

std::vector<Token> QueryHandler::get_tokens() { return queryTokens; }