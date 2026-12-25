#include "verify.h"
#include <cmark.h>
#include <ctype.h>
#include <stdio.h>
#include <string.h>

static bool external(const char *url) {
  const unsigned char *p = (const unsigned char *)url;
  if (!isalpha(*p))
    return url[0] == '/' && url[1] == '/';
  do {
    ++p;
  } while (isalnum(*p) || *p == '+' || *p == '-' || *p == '.');
  return *p == ':';
}

// cmark decodes entities and escapes in the URL. For diagnostics, recover the
// spelling from the source, excluding angle brackets and any optional title.
static void print_destination(const char *start, const char *end,
                              const char *url) {
  const char *dest = nullptr;
  for (const char *p = start; p + 1 < end; ++p) {
    if (p[0] == ']' && p[1] == '(') {
      dest = p + 2;
      break;
    }
  }
  if (!dest) {
    fputs(url, stderr);
    return;
  }
  while (dest < end && isspace((unsigned char)*dest))
    ++dest;
  bool angle = dest < end && *dest == '<';
  if (angle)
    ++dest;
  const char *p = dest;
  int depth = 0;
  for (; p < end; ++p) {
    if (*p == '\\' && p + 1 < end) {
      ++p;
    } else if (angle) {
      if (*p == '>')
        break;
    } else if (isspace((unsigned char)*p) || (*p == ')' && depth == 0)) {
      break;
    } else if (*p == '(') {
      ++depth;
    } else if (*p == ')') {
      --depth;
    }
  }
  fwrite(dest, 1, (size_t)(p - dest), stderr);
}

bool verify_markdown(const struct document *doc) {
  const char *text = doc->text;
  cmark_node *tree = cmark_parse_document(text, doc->length, CMARK_OPT_DEFAULT);
  if (!tree) {
    diagnostic("%s: cannot parse Markdown\n", doc->path);
    return false;
  }
  bool ok = true;
  cmark_iter *it = cmark_iter_new(tree);
  int current = 1;
  int extra_lines = 0;
  const char *line = text;
  while (cmark_iter_next(it) != CMARK_EVENT_DONE) {
    if (cmark_iter_get_event_type(it) != CMARK_EVENT_ENTER)
      continue;
    cmark_node *node = cmark_iter_get_node(it);
    cmark_node_type type = cmark_node_get_type(node);
    if (type == CMARK_NODE_PARAGRAPH || type == CMARK_NODE_HEADING)
      extra_lines = 0;
    if (type != CMARK_NODE_LINK && type != CMARK_NODE_IMAGE)
      continue;

    // cmark reports the line of the closing ']' for a wrapped label.
    cmark_node *label = cmark_node_first_child(node);
    int number = cmark_node_get_start_line(label ? label : node) + extra_lines;
    int closing = cmark_node_get_start_line(node) + extra_lines;
    while (current < closing && *line) {
      line += strcspn(line, "\n");
      if (*line == '\n')
        ++line;
      ++current;
    }
    size_t first =
        number == closing ? (size_t)cmark_node_get_start_column(node) - 1 : 0;
    size_t last = (size_t)cmark_node_get_end_column(node);
    size_t remaining = doc->length - (size_t)(line - text);
    bool span = first < last && last <= remaining;
    if (span && line[last - 1] == ']' &&
        (line[first] == '[' || line[first] == '!'))
      continue; // Reference-style link.
    if (span && line[last - 1] == ')') {
      // Destination and title line breaks are absent from cmark's line
      // counter until the next block. Count only those after the label.
      if (label) {
        size_t pos =
            (size_t)cmark_node_get_end_column(cmark_node_last_child(node));
        if (pos < last - 1 && line[pos] == ']' && line[pos + 1] == '(')
          first = pos;
      }
      for (size_t i = first; i < last; ++i)
        if (line[i] == '\n')
          ++extra_lines;
    }
    const char *url = cmark_node_get_url(node);
    if (!*url || *url == '#' || external(url))
      continue;
    const char *reason = check_path(doc, url);
    if (reason) {
      diagnostic("%s:%d: %s '", doc->path, number, reason);
      if (span && line[last - 1] == ')')
        print_destination(line + first, line + last, url);
      else
        fputs(url, stderr);
      fputs("'\n", stderr);
      ok = false;
    }
  }
  cmark_iter_free(it);
  cmark_node_free(tree);
  return ok;
}
