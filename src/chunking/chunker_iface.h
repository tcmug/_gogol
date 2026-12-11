// chunker_iface.h — Chunker interface for pluggable file splitting strategies
#pragma once
#include "chunking/chunker.h"
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

class IChunker {
public:
    virtual ~IChunker() = default;

    // Can this chunker handle the given file extension?
    virtual bool supports(const std::string &ext) const = 0;

    // Chunk file content into embeddable pieces
    virtual std::vector<Chunk> chunk(const std::string &content,
                                   const std::string &path) = 0;

    // Chunking-behavior version. Bump it when a change would chunk an UNCHANGED file
    // differently: the scanner folds it into each file's stored hash, so every file
    // this chunker handles is re-chunked once on the next refresh (and no other file).
    // Unchanged chunk text keeps its content id, so only new chunk text is embedded.
    virtual uint32_t version() const { return 1; }
};

// Fold a chunker version into a file's stat-hash (identity for version 1, so files
// indexed before versions existed are not re-chunked by this change alone).
inline uint64_t versioned_hash(uint64_t stat_hash, uint32_t chunker_version) {
    if (chunker_version <= 1) return stat_hash;
    return (stat_hash ^ (0x9E3779B97F4A7C15ULL * chunker_version)) * 0x100000001b3ULL;
}

// Tree-sitter AST chunker — splits at top-level declarations
class TreeSitterChunker : public IChunker {
public:
    bool supports(const std::string &ext) const override;
    std::vector<Chunk> chunk(const std::string &content,
                           const std::string &path) override;
};

// Window chunker — fixed-size character window with overlap (fallback)
class WindowChunker : public IChunker {
public:
    bool supports(const std::string &) const override { return true; } // universal fallback
    std::vector<Chunk> chunk(const std::string &content,
                           const std::string &path) override;
};

// RST chunker — splits reStructuredText at real section headers only.
// A section header is a non-blank title line immediately followed by an
// underline of a single repeated char (=, -, ~, ^, ") of length >= 3.
// Standalone underlines (transitions/table separators) do NOT split, so
// Property/Method tables stay intact. The title (not the underline) is the
// heading. Files with no title+underline pairs yield one chunk and the
// universal WindowChunker fallback then applies at ingest.
class RstChunker : public IChunker {
public:
    bool supports(const std::string &ext) const override;
    std::vector<Chunk> chunk(const std::string &content,
                           const std::string &path) override;
};

// Markdown chunker — sections at # / ## headings, fence-aware, size-bounded.
//  - Headings inside fenced code blocks (``` or ~~~, closed only by a fence of the same
//    char and at least the same length) are content, never split points.
//  - YAML frontmatter at the top of the file joins the first section.
//  - Sections under kMinChars merge FORWARD into the next section (an H1 intro joins the
//    section it introduces; a heading with no body never stands alone). A tiny last
//    section merges backward.
//  - Sections over kMaxChars split at their ### then #### headings (fence-aware), then by
//    line windows of at most kWindowChars, so no chunk overflows the embedder's context
//    (~2,048 tokens; markdown runs ~3.7-4.3 chars/token).
class MarkdownChunker : public IChunker {
public:
    // v2: fence-aware, frontmatter, tiny-merge, oversized-split (replaced the v1
    // RegexChunker("^#{1,2} ") rule; PRD 1031cc3).
    uint32_t version() const override { return 2; }

    static constexpr size_t kMinChars = 160;      // ~40 tokens
    static constexpr size_t kMaxChars = 2400;     // ~550 tokens: split at ###/####
    static constexpr size_t kWindowChars = 4000;  // ~1,100 tokens: hard cap per chunk

    bool supports(const std::string &ext) const override;
    std::vector<Chunk> chunk(const std::string &content,
                           const std::string &path) override;
};

// Regex chunker — splits at lines matching a regex pattern.
// Use for structured text formats without tree-sitter support.
// The regex is matched against each line. Matching lines start a new chunk.
// The matched line becomes the heading.
class RegexChunker : public IChunker {
public:
    // exts: supported extensions (e.g., {".graphql", ".gql"})
    // pattern: regex that identifies chunk boundaries (matched per line)
    explicit RegexChunker(std::vector<std::string> exts, const std::string &pattern)
            : exts_(std::move(exts)), pattern_(pattern) {}

    bool supports(const std::string &ext) const override;
    std::vector<Chunk> chunk(const std::string &content,
                           const std::string &path) override;

private:
    std::vector<std::string> exts_;
    std::string pattern_;
};

// Get ordered list of chunkers (tried in order, first match wins)
std::vector<std::unique_ptr<IChunker>> default_chunkers();

// The default set of file extensions to index when no explicit `ext=` list is
// configured (the configless / git-identity path). This is the ONE place the
// built-in extension set is defined: it is derived from the chunkers gogol
// actually has — the tree-sitter grammars (has_treesitter_grammar) plus the
// built-in structured-text chunkers (markdown, GraphQL, YAML, SQL, RST). Extensions are
// lowercase, with a leading dot (".ts", ".md"). The universal WindowChunker is
// intentionally NOT enumerated — it matches everything, so including it would
// index every file type; the default set is code + structured-doc formats only.
std::vector<std::string> default_index_extensions();
