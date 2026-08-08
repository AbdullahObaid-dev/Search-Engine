# SemProject — C++ Local File Search Engine

A desktop search engine for local files, built from scratch in **C++17 and Qt**. It indexes `.txt`, `.pdf`, and `.docx` documents into a **parallel-built inverted index** and ranks results using **Okapi BM25**. Positional postings enable exact phrase search such as `"machine learning"` without falling back to a separate substring-search implementation.

---

## What it does

* **Real ranked search with BM25.** [`InvertedIndex`](Search%20Engine/InvertedIndex.cpp) builds a real inverted index with postings sorted by document ID and precomputed IDF values. [`SearchEngine`](Search%20Engine/SearchEngine.cpp) scores queries using the standard Okapi BM25 formula. `k1` and `b` are configurable from Settings rather than hardcoded.

* **Parallel indexing.** [`Parsing::parseDocuments`](Search%20Engine/Parsing.cpp) distributes files across worker threads using an atomic work queue. Index construction follows the same approach: each worker builds local postings independently, followed by a parallel merge pass that coalesces them into the final posting pool.

* **Exact phrase search using positional postings.** Quoted queries reuse the same inverted index instead of falling back to a separate substring-search implementation. The search engine looks up each term's posting list and checks token positions for adjacency, so `"machine learning"` only matches documents where those terms actually occur next to each other.

* **`.txt`, `.pdf`, and `.docx` through one pipeline.** PDF text is extracted with Poppler, while DOCX files are read by unzipping `word/document.xml` with libzip and parsing it with pugixml. Every format is converted into the same [`Document`](Search%20Engine/Document.cpp) representation and passed through the same tokenizer, so ranking behaves consistently across formats.

* **Thread-safe indexing and searching.** [`PublicInterface`](Search%20Engine/PublicInterface.cpp) protects the index with a `std::shared_mutex`. Searches take a shared lock while rebuilding the index takes an exclusive lock, preventing a query from observing a partially rebuilt index. The Qt UI additionally disables search and file-selection controls while indexing is in progress.

* **Search results connect back to the original files.** Results show matching lines using the text captured during document parsing. Double-clicking a line, or choosing **Open in Editor**, attempts to open the original file at the relevant location in an external editor.

---

## Architecture

```text
Files (.txt / .pdf / .docx)
        │
        ▼
 Parsing::parseDocuments
        │
        │  N worker threads
        │  atomic work queue
        ▼
 vector<Document>
        │
        │  tokens + positions
        │  term frequencies
        │  captured text
        ▼
 InvertedIndex
        │
        │  per-thread postings
        │  parallel merge
        │  IDF + avgdl
        ▼
 QueryHandler
        │
        │  same tokenization rules
        ▼
 SearchEngine
        │
        │  BM25 scoring
        │  phrase adjacency
        ▼
 SearchResult[]
        │
        ▼
 PublicInterface
        │
        │  thread-safe application facade
        ▼
 MainWindow (Qt)
        │
        ├── ranked results
        ├── matching-line preview
        ├── indexed-files sidebar
        └── BM25 settings
```

`PublicInterface` is the application layer exposed to the GUI. It owns the document store, inverted index, and search engine, and provides the synchronization boundary for indexing and searching.

`MainWindow` therefore does not need to know how postings, BM25 scoring, parsing, or indexing concurrency work.

---

## Search and ranking

The search engine uses **Okapi BM25**, rather than simple substring matching or raw term frequency.

For a query term `t` and document `D`:

$$
BM25(D,Q)=
\sum_{t\in Q}
IDF(t)
\frac{f(t,D)(k_1+1)}
{f(t,D)+k_1\left(1-b+b\frac{|D|}{avgdl}\right)}
$$

where:

* `f(t,D)` — frequency of term `t` in document `D`
* `|D|` — document length
* `avgdl` — average document length across the indexed corpus
* `k1` — controls term-frequency saturation
* `b` — controls document-length normalization
* `IDF(t)` — inverse document frequency of the term

`k1` and `b` can be changed from the application's Settings panel.

### Why BM25?

The corpus can contain documents with dramatically different lengths: a one-line text file and a 100-page PDF should not be treated the same way.

BM25 accounts for both:

1. **Term frequency** — repeated occurrences increase relevance, but with diminishing returns.
2. **Document length** — a term appearing twice in a short note is generally more significant than the same term appearing twice in a huge document.

This produces more useful rankings than a basic TF-IDF or substring-based implementation.

---

## Index structure

The core data structure is an **inverted index**:

```text
term
 │
 └── posting range
       │
       ├── document ID
       │     └── token positions
       │
       ├── document ID
       │     └── token positions
       │
       └── ...
```

Instead of storing a separate `std::vector` for every term, postings live in one contiguous pool.

Each term stores a `{start, length}` range into that pool:

```text
term → {start, length}
             │
             ▼
      shared posting pool
      ┌───────────────────────┐
      │ Posting │ Posting │ … │
      └───────────────────────┘
```

This reduces the number of small allocations and keeps posting data compact.

Postings are sorted by document ID, allowing the search engine to efficiently traverse the documents associated with a query term.

---

## Phrase search

Phrase queries use the same positional inverted index.

For example:

```text
"machine learning"
```

is tokenized as:

```text
machine
learning
```

The search engine retrieves both posting lists and checks their token positions.

If a document contains:

```text
machine → position 17
learning → position 18
```

the phrase matches.

But:

```text
machine → position 17
learning → position 23
```

does not.

This means phrase search checks **actual token adjacency**, rather than simply checking whether both words occur somewhere in the document.

---

## Indexing & concurrency

There are two main stages where the project uses parallelism.

### 1. Parallel document parsing

The parser first builds the list of files that need to be indexed.

Worker threads then repeatedly claim the next file through an atomic counter:

```text
             file list
                 │
        ┌────────┼────────┐
        ▼        ▼        ▼
     Thread 1 Thread 2 Thread 3 ...
        │        │        │
        └────────┼────────┘
                 ▼
          vector<Document>
```

There are no fixed file batches. Each worker takes the next available file, so faster workers naturally process more files.

This avoids a situation where one thread receives several unusually large PDFs while other threads finish their smaller files and sit idle.

### 2. Parallel inverted-index construction

The index builder uses a similar strategy.

Each worker first creates its own local postings map:

```text
Thread 1 → local postings
Thread 2 → local postings
Thread 3 → local postings
        ...
```

Because workers write to independent maps, there is no shared-map lock contention during this stage.

A second parallel pass then merges those local maps into the final posting pool and coalesces postings belonging to the same term.

The result is one globally ordered inverted index without requiring every indexing worker to synchronize on the same hash table.

---

## Thread safety

`PublicInterface` uses a `std::shared_mutex` as the application's correctness boundary.

### Searching

Multiple readers can acquire a shared lock:

```text
Search ──┐
Search ──┼── shared lock ──► index
Search ──┘
```

### Rebuilding

Index replacement requires an exclusive lock:

```text
Reindex ── exclusive lock ──► index
```

This guarantees that a query cannot observe a partially rebuilt index.

The UI also disables search, folder selection, and file selection while indexing is running. This is primarily a UX decision and avoids unnecessary lock contention; the mutex remains the backend correctness guarantee if another caller accesses the interface directly.

---

## Consistent tokenization

Queries and documents use the same normalization and tokenization rules.

Documents are normalized through [`Parsing::preprocess_inplace`](Search%20Engine/Parsing.cpp), while [`QueryHandler`](Search%20Engine/QueryHandler.cpp) applies the same rules before tokenizing a query.

The pipeline currently performs:

* lowercasing
* punctuation handling
* token extraction
* stopword handling

for both documents and queries.

Therefore:

```text
Machine Learning
```

and:

```text
machine-learning
```

are normalized consistently instead of being treated as unrelated strings.

---

## Cached document text

The application stores the text captured during parsing separately from its tokenized representation.

This gives the project two representations of a document:

```text
Document
├── captured text
│   └── used for previews and matching lines
│
└── tokenized representation
    ├── tokens
    └── term frequencies
```

The UI therefore does not need to reopen the source file every time a result is selected.

This is particularly useful for PDFs, where reopening a result and extracting its text again would otherwise repeat the Poppler extraction step.

---

## Document formats

### TXT

Plain-text files are read directly and passed through the standard preprocessing and tokenization pipeline.

### PDF

PDF text is extracted using **Poppler's C++ interface (`poppler-cpp`)**.

### DOCX

DOCX files are ZIP containers. The application:

1. Opens the `.docx` archive using libzip.
2. Extracts `word/document.xml`.
3. Parses the XML using pugixml.
4. Converts the document contents into the common `Document` representation.
5. Passes the resulting text through the same tokenizer used for every other format.

The search engine therefore does not need format-specific ranking logic.

---

## Tech stack

| Layer           | Technology                | Purpose                             |
| --------------- | ------------------------- | ----------------------------------- |
| Language        | **C++17**                 | Core application and search engine  |
| GUI             | **Qt Widgets**            | Desktop interface                   |
| Build           | **CMake + Ninja**         | Build configuration                 |
| PDF extraction  | **Poppler / poppler-cpp** | PDF text extraction                 |
| DOCX extraction | **libzip + pugixml**      | DOCX archive/XML parsing            |
| Hash maps       | **robin_hood**            | Header-only hash-map implementation |
| Concurrency     | **C++ threads + atomics** | Parallel parsing and indexing       |
| Synchronization | **`std::shared_mutex`**   | Thread-safe index access            |

Qt6 is preferred, with a Qt5 fallback path in `CMakeLists.txt`.

---

## Getting started

### Prerequisites

The project is currently developed and verified on **macOS**.

You need:

* C++17-compatible compiler
* CMake 3.16+
* Ninja
* Qt6 or Qt5
* pkg-config
* Poppler
* libzip

### Install dependencies

With Homebrew:

```bash
brew install pkg-config poppler libzip
```

Qt can be installed through Homebrew as well, or through the official Qt distribution.

If CMake cannot locate Qt automatically, provide its installation prefix:

```bash
-DCMAKE_PREFIX_PATH=/path/to/Qt/6.x.x/macos
```

### Optional OpenMP support

OpenMP is optional.

To enable OpenMP on macOS:

```bash
brew install libomp
```

The project does **not** require OpenMP to build or run. Without OpenMP, the relevant OpenMP pragmas are ignored and the affected work executes without OpenMP parallelism.

### Build

From the repository root:

```bash
cd "Search Engine"

mkdir build
cd build

cmake .. -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build .
```

The resulting executable is:

```text
SearchEngine
```

Run it, click the folder button, and select a directory containing `.txt`, `.pdf`, and/or `.docx` files.

---

## Platform status

The project currently builds and links against Homebrew-style dependencies on **macOS**.

Linux should work with equivalent development packages installed through the distribution's package manager, but Linux has not yet been formally verified.

Qt5 is supported through the CMake fallback path, although development and verification have primarily been performed with Qt6.

---

## Usage

### Search

Type into the search box.

Results are ranked by BM25 and update as you type. Search input is debounced so the application does not rebuild query results on every individual keystroke.

### Phrase search

Wrap a query in quotes:

```text
"machine learning"
```

This performs positional phrase matching rather than a normal bag-of-words BM25 query.

### Preview

Select a result to see the relevant matching lines in the preview pane.

The preview uses the captured document text rather than reopening and reparsing the source file.

### Open in editor

Double-click a matching line, or right-click it and choose:

```text
Open in Editor
```

The application attempts to open the original file at the selected line in an external editor.

### Indexed files

The **☰** button opens the indexed-files sidebar.

### Settings

The **⚙** button opens application settings, including the BM25 parameters:

```text
k1
b
```

---

## Design decisions

### BM25 instead of simple TF-IDF

BM25 provides term-frequency saturation and document-length normalization, making it better suited to a mixed local corpus containing both short notes and long documents.

### One tokenizer for everything

Documents and queries use the same normalization and tokenization rules.

This prevents subtle mismatches where a document and an apparently identical query are tokenized differently.

### Positional postings

Token positions are stored alongside document IDs.

That makes exact phrase matching possible without maintaining a completely separate phrase-search index.

### Flat posting pool

Postings are stored in one contiguous pool with term ranges rather than allocating a separate vector for every unique term.

This reduces allocation overhead and keeps the index representation compact.

### Local maps during parallel construction

Index-building threads write to independent local maps first rather than synchronizing on a single global postings map.

The local structures are merged afterward.

This trades some additional memory for substantially less synchronization during the expensive construction stage.

### Cached document text

Text is captured during parsing and retained alongside the tokenized representation.

This makes previews and line navigation fast without repeatedly reopening files or re-extracting PDF text.

### Thread-safe backend

The application does not rely solely on the GUI to prevent unsafe concurrent access.

The backend itself enforces index access rules with `std::shared_mutex`, making the thread-safety guarantee part of the application architecture rather than merely a UI convention.

---

## Known limitations

### No persistent index

The index currently exists only in memory.

Closing the application discards the index, so indexed folders must be processed again on the next launch.

**Next step:** serialize the parsed documents and inverted index to disk so subsequent launches can load an existing index instead of rebuilding it.

### ASCII-only tokenization

`Parsing::preprocess_inplace` currently discards bytes greater than or equal to `0x80`.

As a result, accented characters and non-Latin scripts are not tokenized correctly.

**Next step:** replace the current byte-oriented tokenizer with Unicode-aware text processing.

### Stopword list is not currently initialized

Stopword support exists through:

```cpp
Parsing::initialize_stopwords(path)
```

but the application does not currently call this during startup.

Consequently, words such as:

```text
the
a
is
```

are currently indexed normally.

**Next step:** load a configurable stopword list during application initialization.

### No incremental indexing

Adding a file to an existing corpus currently causes the inverted index to be rebuilt rather than inserting only the new document.

**Next step:** support incremental document insertion and deletion while preserving the existing index.

### No automated test suite yet

There are currently no automated tests.

The highest-value initial tests would cover:

* tokenizer normalization
* punctuation handling
* document term frequencies
* BM25 scoring
* phrase adjacency
* empty queries
* duplicate terms
* stopword behavior
* document/index consistency

---

## Project structure

```text
Search Engine/
├── README.md
├── LICENSE
├── gitignore
├── stopwords.txt
│
└── Search Engine/
    ├── CMakeLists.txt
    │
    ├── main.cpp
    ├── mainwindow.cpp
    ├── mainwindow.h
    ├── mainwindow.ui
    ├── searchwindow.cpp
    ├── searchwindow.h
    └── PreviewTextEdit.h
    │
    ├── PublicInterface.cpp
    ├── PublicInterface.h
    │
    ├── Document.cpp
    ├── Document.h
    ├── InvertedIndex.cpp
    ├── InvertedIndex.h
    ├── Parsing.cpp
    ├── Parsing.h
    ├── Posting.cpp
    ├── Posting.h
    ├── QueryHandler.cpp
    ├── QueryHandler.h
    ├── SearchEngine.cpp
    ├── SearchEngine.h
    ├── Token.cpp
    └── Token.h
    │
    ├── pugixml.cpp
    ├── pugixml.hpp
    ├── pugiconfig.hpp
    └── robin_hood.h
```

The `build/` directory is intentionally omitted from the repository structure because it contains generated build artifacts and should not be committed to Git.

---

## Roadmap

The most valuable improvements planned for the project are:

* Persistent on-disk index
* Incremental file indexing
* File modification/deletion detection
* Unicode-aware tokenization
* Configurable stopword lists
* Automated unit/integration tests
* Linux verification
* Search result highlighting
* Index statistics and diagnostics

---

## License

MIT — see [`LICENSE`](LICENSE).
