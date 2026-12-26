#ifndef OLIVIA_VERIFY_H
#define OLIVIA_VERIFY_H

#include <cmark.h>
#include <stddef.h>
#include <stdio.h>

#ifdef _WIN32
#define diagnostic(...) fprintf_s(stderr, __VA_ARGS__)
#else
#define diagnostic(...) fprintf(stderr, __VA_ARGS__)
#endif

// One run owns all cached headings, including targets outside the scan.
struct verification {
  struct heading_index *headings;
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
[[nodiscard]] bool verify_markdown(const struct document *doc);

// Return a diagnostic or nullptr on success. Check the path before the
// fragment.
[[nodiscard]] const char *check_link(const struct document *doc,
                                     const char *url);

// Borrow the parsed document and copy its headings into the run's index.
[[nodiscard]] bool index_headings(const struct document *doc);
[[nodiscard]] const struct heading_index *
find_headings(const struct verification *run, const char *path);
[[nodiscard]] bool has_heading(const struct heading_index *index,
                               const char *anchor);
void free_headings(struct verification *run);

#endif
