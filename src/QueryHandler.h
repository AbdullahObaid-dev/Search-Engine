#ifndef QUERYHANDLER_H
#define QUERYHANDLER_H

#include "InvertedIndex.h"
#include "Token.h"
#include "robin_hood.h"
#include <cmath>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

class QueryHandler {
public:
  std::vector<Token> queryTokens;

  explicit QueryHandler(const std::string &query);
  std::vector<Token> get_tokens();

private:

  std::string normalizedQuery;
};

#endif
