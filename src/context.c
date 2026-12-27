#include "verify.h"
#include <stdlib.h>
#include <string.h>

// Keep the incoming edge for diagnostics. Each child starts on its parent's
// pending list, then moves to the run's visited list on first entry.
struct guide {
  struct guide *parent, *next;
  struct guide *first, *last;
  struct file_id id;
  int line;
  bool active;
  char path[];
};

static struct guide *new_guide(struct guide *parent, int line,
                               const char *path) {
  size_t n = strlen(path);
  if (n >= SIZE_MAX - sizeof(struct guide))
    return nullptr;
  struct guide *guide = calloc(1, sizeof(*guide) + n + 1);
  if (guide) {
    guide->parent = parent;
    guide->line = line;
    for (size_t i = 0; i <= n; ++i)
      guide->path[i] = path[i];
  }
  return guide;
}

// Only a link at the start of a distinct item can introduce a path.
// Emphasis can enclose the link alone or the entire choice.
static bool described(cmark_node *link) {
  if (!has_visible_text(link))
    return false;
  bool description = false;
  cmark_node *node = link;
  while (true) {
    if (cmark_node_previous(node))
      return false;
    for (cmark_node *part = cmark_node_next(node); part && !description;
         part = cmark_node_next(part))
      description = has_visible_text(part);
    node = cmark_node_parent(node);
    cmark_node_type type = cmark_node_get_type(node);
    if (type == CMARK_NODE_PARAGRAPH)
      break;
    if (type != CMARK_NODE_EMPH && type != CMARK_NODE_STRONG)
      return false;
  }
  cmark_node *item = cmark_node_parent(node);
  cmark_node *list = cmark_node_parent(item);
  return description && cmark_node_get_type(item) == CMARK_NODE_ITEM &&
         cmark_node_first_child(item) == node &&
         cmark_node_get_type(cmark_node_parent(list)) == CMARK_NODE_DOCUMENT;
}

const char *record_guide(struct guide *source, cmark_node *link, int line,
                         const char *path) {
  struct guide *child = new_guide(source, line, path);
  if (!child)
    return "cannot allocate guide";
  if (source->last)
    source->last->next = child;
  else
    source->first = child;
  source->last = child;
  if (!source->parent && !described(link))
    return "expected a top-level list item with a linked name and task "
           "description";
  return nullptr;
}

static bool enter(struct guide *guide, const struct guide *visited) {
  if (!identify_file(guide->path, &guide->id)) {
    diagnostic("%s: cannot identify guide\n", guide->path);
    return false;
  }
  for (const struct guide *p = visited; p; p = p->next) {
    if (p->id.volume != guide->id.volume || p->id.index != guide->id.index)
      continue;
    diagnostic("%s:%d: %s '%s', first referenced at %s:%d\n",
               guide->parent->path, guide->line,
               p->active ? "context cycle" : "duplicate guide", guide->path,
               p->parent ? p->parent->path : p->path, p->line);
    return false;
  }
  guide->active = true;
  return true;
}

bool verify_context(void) {
  struct verification run = {};
  struct guide *root = new_guide(nullptr, 1, "AGENTS.md");
  if (!root || !enter(root, nullptr)) {
    free(root);
    return false;
  }
  struct guide *visited = root;
  run.guide = root;
  bool ok = read_document(&run, root->path, verify_markdown);
  size_t count = 0;
  for (struct guide *child = root->first; child; child = child->next)
    ++count;
  if (count != 8) {
    diagnostic("AGENTS.md: expected 8 context paths, found %zu\n", count);
    ok = false;
  }

  // Depth-first traversal without retaining parse trees or using the C
  // call stack for arbitrarily deep chains. Only ancestors remain active.
  while (run.guide) {
    struct guide *source = run.guide;
    struct guide *child = source->first;
    if (!child) {
      source->active = false;
      run.guide = source->parent;
      continue;
    }
    source->first = child->next;
    if (!enter(child, visited)) {
      ok = false;
      free(child);
      continue;
    }
    child->next = visited;
    visited = child;
    run.guide = child;
    if (!read_document(&run, child->path, verify_markdown))
      ok = false;
  }
  while (visited) {
    struct guide *next = visited->next;
    free(visited);
    visited = next;
  }
  free_headings(&run);
  return ok;
}
