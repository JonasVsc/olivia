#include "verify.h"
#include <buffer.h>
#include <ctype.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <utf8.h>

#ifdef _WIN32
#include <sdkddkver.h>

// The Windows SDK selects ICU declarations using NTDDI_VERSION.
#include <icu.h>
#else
#include <unicode/ucasemap.h>
#include <unicode/uchar.h>
#endif

struct anchor {
  struct anchor *next;
  size_t next_suffix;
  char name[];
};

struct heading_index {
  struct heading_index *next;
  struct anchor *anchors;
  char path[];
};

const struct heading_index *find_headings(const struct verification *run,
                                          const char *path) {
  for (const struct heading_index *p = run->headings; p; p = p->next)
    if (!strcmp(p->path, path))
      return p;
  return nullptr;
}

static struct anchor *lookup(const struct heading_index *index,
                             const char *name) {
  for (struct anchor *a = index->anchors; a; a = a->next)
    if (!strcmp(a->name, name))
      return a;
  return nullptr;
}

bool has_heading(const struct heading_index *index, const char *name) {
  return lookup(index, name) != nullptr;
}

static void free_index(struct heading_index *index) {
  while (index->anchors) {
    struct anchor *a = index->anchors;
    index->anchors = a->next;
    free(a);
  }
  free(index);
}

void free_headings(struct verification *run) {
  while (run->headings) {
    struct heading_index *index = run->headings;
    run->headings = index->next;
    free_index(index);
  }
}

// Text and code leaves include visible labels without markup or destinations.
static bool visible_text(cmark_node *root, cmark_strbuf *text) {
  bool ok = true;
  cmark_iter *it = cmark_iter_new(root);
  while (cmark_iter_next(it) != CMARK_EVENT_DONE) {
    cmark_node *node = cmark_iter_get_node(it);
    cmark_node_type type = cmark_node_get_type(node);
    if (type != CMARK_NODE_TEXT && type != CMARK_NODE_CODE)
      continue;
    const char *s = cmark_node_get_literal(node);
    size_t n = strlen(s);
    // cmark reserves half of its signed size range for buffer growth.
    if (n > (size_t)(INT32_MAX / 2 - text->size)) {
      ok = false;
      break;
    }
    cmark_strbuf_put(text, (const uint8_t *)s, (bufsize_t)n);
  }
  cmark_iter_free(it);
  return ok;
}

bool has_visible_text(cmark_node *node) {
  cmark_strbuf text = CMARK_BUF_INIT(cmark_get_default_mem_allocator());
  bool found = false;
  if (visible_text(node, &text)) {
    for (int32_t i = 0; i < text.size;) {
      int32_t c;
      int bytes = cmark_utf8proc_iterate(text.ptr + i, text.size - i, &c);
      if (bytes <= 0 || bytes > text.size - i)
        break;
      i += bytes;
      // Some invisible fillers are classified as letters in Unicode.
      if (u_isalnum(c) &&
          !u_hasBinaryProperty(c, UCHAR_DEFAULT_IGNORABLE_CODE_POINT)) {
        found = true;
        break;
      }
    }
  }
  cmark_strbuf_free(&text);
  return found;
}

// Filter in place after lowercasing. Removing punctuation can join two
// whitespace runs, even across differently formatted inline nodes.
static size_t normalize_anchor(char *name, int32_t length) {
  size_t used = 0;
  bool space = false;
  for (int32_t pos = 0; pos < length;) {
    int32_t start = pos;
    int32_t c;
    int bytes =
        cmark_utf8proc_iterate((const uint8_t *)name + pos, length - pos, &c);
    if (bytes <= 0 || bytes > length - pos)
      return SIZE_MAX;
    pos += bytes;
    if (c != '-' && c != '_' &&
        (c < 128 ? ispunct((unsigned char)c) : u_ispunct(c)))
      continue;
    if (u_isUWhiteSpace(c)) {
      if (!space)
        name[used++] = '-';
      space = true;
    } else {
      space = false;
      while (start < pos)
        name[used++] = name[start++];
    }
  }
  name[used] = '\0';
  return used;
}

static bool add_heading(struct heading_index *index, cmark_node *heading,
                        const UCaseMap *map) {
  cmark_strbuf text = CMARK_BUF_INIT(cmark_get_default_mem_allocator());
  if (!visible_text(heading, &text)) {
    cmark_strbuf_free(&text);
    return false;
  }
  UErrorCode status = U_ZERO_ERROR;
  const char *source = (const char *)text.ptr;
  int32_t needed =
      ucasemap_utf8ToLower(map, nullptr, 0, source, text.size, &status);
  if ((U_FAILURE(status) && status != U_BUFFER_OVERFLOW_ERROR) || needed < 0 ||
      needed == INT32_MAX) {
    cmark_strbuf_free(&text);
    return false;
  }
  // Room for '-', every decimal digit of a size_t and the terminator.
  constexpr size_t suffix_capacity = 3 * sizeof(size_t) + 2;
  struct anchor *entry =
      malloc(sizeof(*entry) + (size_t)needed + suffix_capacity);
  status = U_ZERO_ERROR;
  if (!entry ||
      ucasemap_utf8ToLower(map, entry->name, needed + 1, source, text.size,
                           &status) != needed ||
      U_FAILURE(status)) {
    cmark_strbuf_free(&text);
    free(entry);
    return false;
  }
  cmark_strbuf_free(&text);
  size_t base = normalize_anchor(entry->name, needed);
  if (base == SIZE_MAX) {
    free(entry);
    return false;
  }
  struct anchor *original = lookup(index, entry->name);
  if (original) {
    // Literal names like "step-1" may already occupy a generated suffix.
    do {
#ifdef _WIN32
      int n = sprintf_s(entry->name + base, suffix_capacity, "-%zu",
                        original->next_suffix++);
#else
      int n = snprintf(entry->name + base, suffix_capacity, "-%zu",
                       original->next_suffix++);
#endif
      if (n < 0 || (size_t)n >= suffix_capacity) {
        free(entry);
        return false;
      }
    } while (has_heading(index, entry->name));
  }
  entry->next_suffix = 1;
  entry->next = index->anchors;
  index->anchors = entry;
  return true;
}

bool index_headings(const struct document *doc) {
  size_t n = strlen(doc->path);
  if (n >= SIZE_MAX - sizeof(struct heading_index))
    return false;
  struct heading_index *index = malloc(sizeof(*index) + n + 1);
  if (!index)
    return false;
  for (size_t i = 0; i <= n; ++i)
    index->path[i] = doc->path[i];
  index->anchors = nullptr;
  index->next = nullptr;

  UErrorCode status = U_ZERO_ERROR;
  UCaseMap *map = ucasemap_open("", 0, &status);
  bool ok = U_SUCCESS(status) && map;
  int current = 1;
  const char *line = doc->text;
  cmark_iter *it = cmark_iter_new(doc->tree);
  while (ok && cmark_iter_next(it) != CMARK_EVENT_DONE) {
    cmark_node *node = cmark_iter_get_node(it);
    if (cmark_iter_get_event_type(it) != CMARK_EVENT_ENTER ||
        cmark_node_get_type(node) != CMARK_NODE_HEADING)
      continue;
    // cmark also accepts underlines and tabs. Check the actual marker
    // at its source column, including inside lists and block quotes.
    int number = cmark_node_get_start_line(node);
    while (current < number && *line) {
      line += strcspn(line, "\n");
      if (*line == '\n')
        ++line;
      ++current;
    }
    size_t start = (size_t)cmark_node_get_start_column(node) - 1;
    size_t len = strcspn(line, "\n");
    if (start >= len)
      continue;
    size_t hashes = strspn(line + start, "#");
    if (hashes >= 1 && hashes <= 6 && line[start + hashes] == ' ')
      ok = add_heading(index, node, map);
  }
  cmark_iter_free(it);
  if (map)
    ucasemap_close(map);
  if (!ok) {
    free_index(index);
    return false;
  }
  index->next = doc->run->headings;
  doc->run->headings = index;
  return true;
}
