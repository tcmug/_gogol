#include "chunking/chunker.h"

std::vector<Chunk> chunk_window(const std::string &text, int window,
                                int overlap) {
  std::vector<Chunk> chunks;
  size_t i = 0;

  while (i < text.size()) {
    size_t end = std::min(i + (size_t)window, text.size());

    // Count line number at offset i
    uint32_t line = 1;
    for (size_t j = 0; j < i; j++) {
      if (text[j] == '\n')
        line++;
    }

    chunks.push_back({"", line, 0, text.substr(i, end - i)});
    i += window - overlap;
  }
  return chunks;
}
