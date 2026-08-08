#include "Parsing.h"
#include "Document.h"
#include "Token.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <memory>
#include <mutex>
#include <string_view>
#include <thread>
#include <unordered_map>
#include <unordered_set>

#include "pugixml.hpp"
#include <poppler/cpp/poppler-document.h>
#include <poppler/cpp/poppler-page.h>
#include <zip.h>

using namespace std;
namespace fs = std::filesystem;

unordered_set<std::string_view> Parsing::stopwords;
std::string Parsing::stopwordsBuffer;


std::string_view Parsing::preprocess_inplace(char *data, size_t &len) {
  if (len == 0) {
    return std::string_view();
  }

  size_t write = 0;
  bool lastSpace = true;
  bool prevIsAlnum = false;

  static constexpr uint8_t PRINTABLE = 1, ALNUM = 2;

  static const std::array<uint8_t, 128> charFlags = []() {
    std::array<uint8_t, 128> f{};
    for (int i = 32; i < 127; i++) {
      f[i] = (isprint(i) ? PRINTABLE : 0) | (isalnum(i) ? ALNUM : 0);
    }
    return f;
  }();

  static const std::array<unsigned char, 128> lowerTable = []() {
    std::array<unsigned char, 128> tbl{};
    for (int i = 0; i < 128; i++) {
      tbl[i] = static_cast<unsigned char>(tolower(i));
    }
    return tbl;
  }();

  for (size_t i = 0; i < len; i++) {
    unsigned char c = static_cast<unsigned char>(data[i]);
    if (c >= 128) {
      continue;
    }

    uint8_t flags = charFlags[c];
    bool alnum = flags & ALNUM;
    bool keep = false;

    if (flags & PRINTABLE) {
      if (alnum) {
        keep = true;
        c = lowerTable[c];
      } else {
        bool nextIsAlnum =
            (i + 1 < len) && (charFlags[(unsigned char)data[i + 1]] & ALNUM);

        switch (c) {
        case '-':
        case '\'':
        case ':':
        case '_':
        case '.':
        case '+':
        case '&':
        case '/': {
          keep = prevIsAlnum && nextIsAlnum;
          break;
        }
        case '#': {
          keep = !prevIsAlnum && nextIsAlnum;
          break;
        }
        case '%': {
          keep = prevIsAlnum && nextIsAlnum;
          break;
        }
        case '@':
        case '$': {
          keep = prevIsAlnum || nextIsAlnum;
          break;
        }
        default: {
          break;
        }
        }
      }
    }

    if (keep) {
      data[write++] = c;
      lastSpace = false;
    } else if (!lastSpace) {
      data[write++] = ' ';
      lastSpace = true;
    }

    prevIsAlnum = alnum;
  }

  if (write > 0 && data[write - 1] == ' ') {
    write--;
  }
  len = write;
  return string_view(data, write);
}

void Parsing::tokenize_inplace(std::string_view line, size_t lineNumber,
                               int &tokenIndex, std::vector<Token> &tokens) {
  const char *ptr = line.data();
  const char *end = ptr + line.size();

  while (ptr < end) {
    while (ptr < end && *ptr == ' ') {
      ++ptr;
    }
    if (ptr >= end) {
      break;
    }

    const char *start = ptr;
    while (ptr < end && *ptr != ' ') {
      ++ptr;
    }

    size_t len = ptr - start;
    if (len == 0) {
      continue;
    }

    string_view tok(start, len);
    if (Parsing::stopwords.find(tok) == Parsing::stopwords.end()) {
      tokens.emplace_back(tok, lineNumber,
                          static_cast<size_t>(start - line.data()),
                          ++tokenIndex);
    }
  }
}

void Parsing::loadStopwords(const std::string &filePath) {
  std::ifstream file(filePath);
  if (!file.is_open())
    return;

  std::vector<std::string> tmpWords;
  std::string word;

  auto trim = [](std::string &s) {
    auto start = std::find_if_not(s.begin(), s.end(), ::isspace);
    auto end = std::find_if_not(s.rbegin(), s.rend(), ::isspace).base();
    s.assign(start, end);
  };

  while (std::getline(file, word)) {
    trim(word);
    if (!word.empty()) {
      tmpWords.push_back(std::move(word));
    }
  }

  size_t totalSize = 0;
  for (auto &w : tmpWords)
    totalSize += w.size();

  std::string buffer;
  buffer.reserve(totalSize);

  std::unordered_set<std::string_view> localStopwords;
  for (auto &w : tmpWords) {
    size_t pos = buffer.size();
    buffer += w;
    localStopwords.emplace(buffer.data() + pos, w.size());
  }

  Parsing::stopwordsBuffer = std::move(buffer);
  Parsing::stopwords = std::move(localStopwords);
}

void Parsing::initialize_stopwords(const std::string &filePath) {
  loadStopwords(filePath);
}

Document Parsing::parseSingleFile(const fs::path &file, int docID) {
  const auto ext = file.extension().string();
  const auto name = file.filename().string();

  std::string fullBuffer;
  std::string rawCopy;
  std::vector<Token> tokens;
  size_t lineNumber = 0;
  int tokenIndex = -1;

  if (ext == ".txt") {
    std::ifstream doc(file, std::ios::binary | std::ios::ate);
    if (!doc.is_open())
      return Document(name, docID);

    size_t size = doc.tellg();
    doc.seekg(0);

    fullBuffer.resize(size);
    doc.read(fullBuffer.data(), size);
    doc.close();

    rawCopy = fullBuffer;

    tokens.reserve(size / 5);

    size_t start = 0;
    while (start < size) {
      size_t end = fullBuffer.find('\n', start);
      if (end == std::string::npos)
        end = size;

      char *lineStart = fullBuffer.data() + start;
      size_t lineLen = end - start;

      std::string_view processed = preprocess_inplace(lineStart, lineLen);
      tokenize_inplace(processed, lineNumber++, tokenIndex, tokens);

      start = end + 1;
    }
  } else if (ext == ".pdf") {
    auto pdfDoc = std::unique_ptr<poppler::document>(
        poppler::document::load_from_file(file.string()));

    if (!pdfDoc)
      return Document(name, docID);

    std::vector<std::string> pageTexts(pdfDoc->pages());
    fullBuffer.reserve(4096 * pdfDoc->pages());
    tokens.reserve(4096);

#pragma omp parallel for
    for (int i = 0; i < pdfDoc->pages(); ++i) {
      auto page = std::unique_ptr<poppler::page>(pdfDoc->create_page(i));
      if (page)
        pageTexts[i] = page->text().to_latin1() + "\n";
    }

    for (auto &p : pageTexts)
      fullBuffer += p;

    rawCopy = fullBuffer;

    size_t start = 0;
    size_t total = fullBuffer.size();
    while (start < total) {
      size_t end = fullBuffer.find('\n', start);
      if (end == std::string::npos)
        end = total;

      size_t len = end - start;
      std::string_view processed =
          preprocess_inplace(fullBuffer.data() + start, len);

      tokenize_inplace(processed, lineNumber++, tokenIndex, tokens);
      start = end + 1;
    }
  } else if (ext == ".docx") {
    int err = 0;
    zip_t *za = zip_open(file.string().c_str(), ZIP_RDONLY, &err);
    if (!za)
      return Document(name, docID);

    zip_stat_t st;
    zip_stat_init(&st);
    if (zip_stat(za, "word/document.xml", 0, &st) != 0) {
      zip_close(za);
      return Document(name, docID);
    }

    zip_file_t *zf = zip_fopen(za, "word/document.xml", 0);
    if (!zf) {
      zip_close(za);
      return Document(name, docID);
    }

    std::vector<char> xmlBuffer(st.size);
    size_t read = 0;
    while (read < st.size) {
      int n = zip_fread(zf, xmlBuffer.data() + read, st.size - read);
      if (n <= 0)
        break;
      read += n;
    }

    zip_fclose(zf);
    zip_close(za);

    pugi::xml_document xdoc;
    if (!xdoc.load_buffer(xmlBuffer.data(), read))
      return Document(name, docID);

    fullBuffer.reserve(read);
    tokens.reserve(read / 5);

    auto body = xdoc.child("w:document").child("w:body");

    rawCopy.reserve(read);
    for (auto para : body.children("w:p")) {
      size_t before = rawCopy.size();
      for (auto run : para.children("w:r")) {
        auto tnode = run.child("w:t");
        if (tnode && tnode.child_value() && *tnode.child_value())
          rawCopy.append(tnode.child_value());
      }
      if (rawCopy.size() > before)
        rawCopy.push_back('\n');
    }

    for (auto para : body.children("w:p")) {
      size_t paraStart = fullBuffer.size();

      for (auto run : para.children("w:r")) {
        auto tnode = run.child("w:t");

        if (tnode && tnode.child_value() && *tnode.child_value()) {
          fullBuffer.append(tnode.child_value());
          fullBuffer.push_back(' ');
        }
      }

      size_t paraLen = fullBuffer.size() - paraStart;
      if (paraLen == 0)
        continue;

      if (fullBuffer.back() == ' ') {
        paraLen--;
        fullBuffer.pop_back();
      }

      std::string_view processed =
          preprocess_inplace(fullBuffer.data() + paraStart, paraLen);

      tokenize_inplace(processed, lineNumber++, tokenIndex, tokens);
    }
  }

  Document d(name, docID);
  d.set_path(file.string());
  d.loadText(std::move(fullBuffer));
  d.setTokens(std::move(tokens));
  d.setRawText(std::move(rawCopy));
  d.compute_frequencies();

  return d;
}

void Parsing::parseDocuments(const fs::path &location,
                             std::vector<Document> &documents) {
  if (!fs::exists(location)) {
    return;
  }

  vector<fs::path> files;
  for (const auto &file : fs::directory_iterator(location)) {
    if (!fs::is_regular_file(file))
      continue;

    const auto ext = file.path().extension().string();
    const auto name = file.path().filename().string();

    if (name.empty())
      continue;


    bool isTempWordFile = name.size() >= 2 && name[0] == '~' && name[1] == '$';
    bool isHidden = name[0] == '.';
    bool isSupportedExt = (ext == ".txt" || ext == ".pdf" || ext == ".docx");

    if (isTempWordFile || isHidden || !isSupportedExt)
      continue;

    files.push_back(file.path());
  }

  const int base_index = static_cast<int>(documents.size());
  documents.resize(base_index + files.size());

  std::atomic<size_t> nextFile{0};
  const size_t numThreads =
      std::max<size_t>(1, std::thread::hardware_concurrency());

  std::vector<std::thread> workers;
  workers.reserve(numThreads);

  for (size_t t = 0; t < numThreads; ++t) {
    workers.emplace_back([&files, &documents, &nextFile, base_index]() {
      size_t i;
      while ((i = nextFile.fetch_add(1, std::memory_order_relaxed)) <
             files.size()) {
        documents[base_index + i] = Parsing::parseSingleFile(
            files[i], base_index + static_cast<int>(i));
      }
    });
  }

  for (auto &th : workers) {
    if (th.joinable())
      th.join();
  }
}
