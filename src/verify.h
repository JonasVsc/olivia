#ifndef OLIVIA_VERIFY_H
#define OLIVIA_VERIFY_H

#include <cmark.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

#ifdef _WIN32
#define diagnostic(...) fprintf_s(stderr, __VA_ARGS__)
#else
#define diagnostic(...) fprintf(stderr, __VA_ARGS__)
#endif

// One run owns all cached headings, including targets outside the scan.
struct verification {
  struct heading_index *headings;
  struct guide *guide; // Current source during a context check only.
};

// Borrow path and run. The loader owns the normalized text and parse tree
// until it finishes checking links or collecting headings for this file.
struct document {
  struct verification *run;
  const char *path;
  const char *text;
  size_t length;
  cmark_node *tree;
};

[[nodiscard]] bool verify_repository(void);
[[nodiscard]] bool verify_context(void);
[[nodiscard]] bool read_document(struct verification *run, const char *path,
                                 bool (*check)(const struct document *));
[[nodiscard]] bool verify_markdown(const struct document *doc);

// Compare files even when the filesystem accepts aliases for their names.
struct file_id {
  uint64_t volume, index;
};
[[nodiscard]] bool identify_file(const char *path, struct file_id *id);

// Return a diagnostic or nullptr on success. Check the path before the
// fragment.
[[nodiscard]] const char *check_link(const struct document *doc,
                                     cmark_node *link, int line);
// Copy the resolved path before the caller releases it and the parse tree.
[[nodiscard]] const char *record_guide(struct guide *source, cmark_node *link,
                                       int line, const char *path);
// Look for a Unicode letter or digit in the node's visible text.
[[nodiscard]] bool has_visible_text(cmark_node *node);

// Borrow the parsed document and copy its headings into the run's index.
[[nodiscard]] bool index_headings(const struct document *doc);
[[nodiscard]] const struct heading_index *
find_headings(const struct verification *run, const char *path);
[[nodiscard]] bool has_heading(const struct heading_index *index,
                               const char *anchor);
void free_headings(struct verification *run);

#endif
