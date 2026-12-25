#ifndef OLIVIA_VERIFY_H
#define OLIVIA_VERIFY_H

#include <stddef.h>
#include <stdio.h>

#ifdef _WIN32
#define diagnostic(...) fprintf_s(stderr, __VA_ARGS__)
#else
#define diagnostic(...) fprintf(stderr, __VA_ARGS__)
#endif

struct document {
  const char *path;
  const char *text;
  size_t length;
};

[[nodiscard]] bool verify_repository(void);
[[nodiscard]] bool verify_markdown(const struct document *doc);

// Check a local URL path relative to source. Return a diagnostic or nullptr.
[[nodiscard]] const char *check_path(const struct document *doc,
                                     const char *url);

#endif
