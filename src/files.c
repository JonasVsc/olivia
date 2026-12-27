#ifndef _WIN32
#define _POSIX_C_SOURCE 200809L
#endif

#include "verify.h"
#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <io.h>
#include <windows.h>
#else
#include <dirent.h>
#include <sys/stat.h>
#endif

enum kind { MISSING, REGULAR, DIRECTORY, REDIRECT, UNREADABLE };

// A resolved target may use a differently cased extension in the URL.
static bool markdown_target(const char *path) {
  size_t n = strlen(path);
  return n >= 3 && path[n - 3] == '.' &&
         (path[n - 2] == 'm' || path[n - 2] == 'M') &&
         (path[n - 1] == 'd' || path[n - 1] == 'D');
}

static void *allocate(size_t n) {
  void *p = malloc(n);
  if (!p) {
    fputs("Out of memory while checking documentation.\n", stderr);
    exit(EXIT_FAILURE);
  }
  return p;
}

static char *child_path(const char *dir, const char *name) {
  char *path = allocate(strlen(dir) + strlen(name) + 2);
  char *end = path;
  for (const char *p = dir; *p; ++p)
    *end++ = *p;
  if (*dir)
    *end++ = '/';
  for (const char *p = name; *p; ++p)
    *end++ = *p;
  *end = '\0';
  return path;
}

#ifdef _WIN32
static wchar_t *wide_path(const char *path) {
  int n =
      MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, path, -1, nullptr, 0);
  if (!n)
    return nullptr;
  wchar_t *wide = allocate((size_t)n * sizeof(*wide));
  if (!MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, path, -1, wide, n)) {
    free(wide);
    return nullptr;
  }
  return wide;
}

static enum kind file_kind(const char *path) {
  wchar_t *wide = wide_path(path);
  if (!wide)
    return UNREADABLE;
  DWORD attr = GetFileAttributesW(wide);
  DWORD error = GetLastError();
  free(wide);
  if (attr == INVALID_FILE_ATTRIBUTES)
    return error == ERROR_FILE_NOT_FOUND || error == ERROR_PATH_NOT_FOUND
               ? MISSING
               : UNREADABLE;
  if (attr & FILE_ATTRIBUTE_REPARSE_POINT)
    return REDIRECT;
  return (attr & FILE_ATTRIBUTE_DIRECTORY) ? DIRECTORY : REGULAR;
}

static FILE *open_document(const char *path) {
  FILE *file = nullptr;
  wchar_t *wide = wide_path(path);
  if (wide) {
    _wfopen_s(&file, wide, L"rb");
    free(wide);
  }
  return file;
}
#else
static enum kind file_kind(const char *path) {
  struct stat st;
  if (lstat(path, &st) != 0)
    return errno == ENOENT ? MISSING : UNREADABLE;
  if (S_ISLNK(st.st_mode))
    return REDIRECT;
  if (S_ISDIR(st.st_mode))
    return DIRECTORY;
  return S_ISREG(st.st_mode) ? REGULAR : UNREADABLE;
}

static FILE *open_document(const char *path) { return fopen(path, "rb"); }
#endif

bool identify_file(const char *path, struct file_id *id) {
  if (file_kind(path) != REGULAR)
    return false;
#ifdef _WIN32
  FILE *file = open_document(path);
  if (!file)
    return false;
  BY_HANDLE_FILE_INFORMATION info;
  bool ok =
      GetFileInformationByHandle((HANDLE)_get_osfhandle(_fileno(file)), &info);
  fclose(file);
  if (!ok)
    return false;
  id->volume = info.dwVolumeSerialNumber;
  id->index = ((uint64_t)info.nFileIndexHigh << 32) | info.nFileIndexLow;
#else
  struct stat info;
  if (lstat(path, &info) != 0)
    return false;
  id->volume = info.st_dev;
  id->index = info.st_ino;
#endif
  return true;
}

static int hex_digit(char c) {
  if (c >= '0' && c <= '9')
    return c - '0';
  if (c >= 'a' && c <= 'f')
    return c - 'a' + 10;
  if (c >= 'A' && c <= 'F')
    return c - 'A' + 10;
  return -1;
}

// Split URL components before decoding. Encoded slashes and dots still
// participate in path boundary checks.
static bool decode(char *out, const char *url, bool path) {
  while (*url && (!path || (*url != '#' && *url != '?'))) {
    char c = *url++;
    if (c == '%' && url[0] && url[1]) {
      int hi = hex_digit(url[0]);
      int lo = hex_digit(url[1]);
      if (hi >= 0 && lo >= 0) {
        c = (char)(hi * 16 + lo);
        url += 2;
      }
    }
    if (c == '\0' || (path && c == ':'))
      return false;
    *out++ = path && c == '\\' ? '/' : c;
  }
  *out = '\0';
  return true;
}

// Check each component before descending. Following a junction or symbolic
// link could escape the checkout or access a share.
static const char *resolve_path(char *path, char *part, bool *markdown) {
  size_t used = strlen(path);
  while (*part) {
    char *slash = strchr(part, '/');
    if (slash)
      *slash = '\0';
    if (strcmp(part, "..") == 0) {
      if (!used)
        return "path outside repository";
      char *last = strrchr(path, '/');
      used = last ? (size_t)(last - path) : 0;
      path[used] = '\0';
    } else if (*part && strcmp(part, ".") != 0) {
#ifdef _WIN32
      size_t len = strlen(part);
      if (part[len - 1] == '.' || part[len - 1] == ' ')
        return "invalid Windows path";
#endif
      if (used)
        path[used++] = '/';
      while (*part)
        path[used++] = *part++;
      path[used] = '\0';
      switch (file_kind(path)) {
      case MISSING:
        return "missing target";
      case UNREADABLE:
        return "cannot inspect target";
      case REDIRECT:
        return "cannot verify symbolic link or reparse point";
      case REGULAR:
        if (slash)
          return "expected directory";
        *markdown = markdown_target(path);
        break;
      case DIRECTORY:
        break;
      }
    }
    if (!slash)
      break;
    part = slash + 1;
  }
  return nullptr;
}

static const struct heading_index *load_headings(const struct document *doc,
                                                 const char *path) {
  const struct heading_index *index = find_headings(doc->run, path);
  if (index)
    return index;
  bool ok = !strcmp(path, doc->path)
                ? index_headings(doc)
                : read_document(doc->run, path, index_headings);
  return ok ? find_headings(doc->run, path) : nullptr;
}

const char *check_link(const struct document *doc, cmark_node *link, int line) {
  const char *url = cmark_node_get_url(link);
  const char *source = doc->path;
  size_t size = strlen(url) + 1;
  char *decoded = allocate(size);
  if (!decode(decoded, url, true)) {
    free(decoded);
    return "invalid local path";
  }
  const char *slash = strrchr(source, '/');
  size_t base = slash && *decoded != '/' ? (size_t)(slash - source) : 0;
  if (base >= SIZE_MAX - size) {
    free(decoded);
    return "local path too long";
  }
  char *path = allocate(base + size + 1);
  for (size_t i = 0; i < base; ++i)
    path[i] = source[i];
  path[base] = '\0';
  bool same_file = !*decoded;
  bool markdown = same_file;
  const char *error = resolve_path(path, decoded, &markdown);
  const char *target = same_file ? source : path;
  if (!error && doc->run->guide &&
      cmark_node_get_type(link) == CMARK_NODE_LINK) {
    if (markdown)
      error = record_guide(doc->run->guide, link, line, target);
    else if (markdown_target(target))
      error = "expected a Markdown file";
  }
  const char *fragment = strchr(url, '#');
  if (!error && markdown && fragment && fragment[1]) {
    const struct heading_index *index = load_headings(doc, target);
    if (!index)
      error = "cannot check headings";
    else if (!decode(decoded, fragment + 1, false))
      error = "invalid fragment";
    else if (!has_heading(index, decoded))
      error = "missing heading";
  }
  free(path);
  free(decoded);
  return error;
}

// Match cmark's line endings and byte offsets when slicing source spans.
static size_t normalize(char *text, size_t size) {
  size_t i = size >= 3 && !memcmp(text, "\xef\xbb\xbf", 3) ? 3 : 0;
  size_t length = 0;
  while (i < size) {
    char c = text[i++];
    if (c == '\r') {
      if (i < size && text[i] == '\n')
        ++i;
      c = '\n';
    }
    text[length++] = c;
  }
  text[length] = '\0';
  return length;
}

bool read_document(struct verification *run, const char *path,
                   bool (*check)(const struct document *)) {
  FILE *file = open_document(path);
  if (!file) {
#ifdef _WIN32
    char reason[256];
    strerror_s(reason, sizeof(reason), errno);
#else
    const char *reason = strerror(errno);
#endif
    diagnostic("%s: cannot open document (%s)\n", path, reason);
    return false;
  }
  size_t length = 0, capacity = 8192;
  char *text = allocate(capacity + 1);
  while (true) {
    length += fread(text + length, 1, capacity - length, file);
    if (length < capacity)
      break;
    if (capacity > (SIZE_MAX - 1) / 2)
      break;
    capacity *= 2;
    char *more = realloc(text, capacity + 1);
    if (!more)
      break;
    text = more;
  }
  bool ok = feof(file) && !ferror(file);
  fclose(file);
  if (ok) {
    length = normalize(text, length);
    cmark_node *tree = cmark_parse_document(text, length, CMARK_OPT_DEFAULT);
    if (tree) {
      const struct document doc = {.run = run,
                                   .path = path,
                                   .text = text,
                                   .length = length,
                                   .tree = tree};
      ok = check(&doc);
      cmark_node_free(tree);
    } else {
      diagnostic("%s: cannot parse Markdown\n", path);
      ok = false;
    }
  } else {
    diagnostic("%s: cannot read document\n", path);
  }
  free(text);
  return ok;
}

static bool scan_directory(struct verification *run, const char *dir);

static bool visit(struct verification *run, const char *dir, const char *name) {
  if (!strcmp(name, ".") || !strcmp(name, ".."))
    return true;
  size_t n = strlen(name);
  bool markdown = n >= 3 && strcmp(name + n - 3, ".md") == 0;
  bool docs = !*dir && !strcmp(name, "docs");
  if (!*dir && !markdown && !docs)
    return true;

  char *path = child_path(dir, name);
  bool ok = true;
  enum kind kind = file_kind(path);
  if (kind == DIRECTORY) {
    if (*dir || docs)
      ok = scan_directory(run, path);
  } else if (kind == REGULAR && !docs) {
    if (markdown)
      ok = read_document(run, path, verify_markdown);
  } else {
    diagnostic("%s: %s\n", path,
               kind == REDIRECT
                   ? "cannot traverse symbolic link or reparse point"
                   : "cannot inspect documentation entry");
    ok = false;
  }
  free(path);
  return ok;
}

static bool scan_directory(struct verification *run, const char *dir) {
  bool ok = true;
  const char *path = *dir ? dir : ".";
#ifdef _WIN32
  char *pattern = child_path(path, "*");
  wchar_t *wide = wide_path(pattern);
  free(pattern);
  WIN32_FIND_DATAW data;
  HANDLE search = wide ? FindFirstFileW(wide, &data) : INVALID_HANDLE_VALUE;
  free(wide);
  if (search != INVALID_HANDLE_VALUE) {
    do {
      char name[4 * MAX_PATH];
      if (!WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, data.cFileName,
                               -1, name, sizeof(name), nullptr, nullptr)) {
        diagnostic("%s: invalid filename\n", path);
        ok = false;
      } else if (!visit(run, dir, name)) {
        ok = false;
      }
    } while (FindNextFileW(search, &data));
    DWORD error = GetLastError();
    FindClose(search);
    if (error == ERROR_NO_MORE_FILES)
      return ok;
  }
#else
  DIR *stream = opendir(path);
  if (stream) {
    errno = 0;
    struct dirent *entry;
    while ((entry = readdir(stream))) {
      if (!visit(run, dir, entry->d_name))
        ok = false;
      errno = 0;
    }
    int error = errno;
    closedir(stream);
    if (!error)
      return ok;
  }
#endif
  diagnostic("%s: cannot list directory\n", path);
  return false;
}

bool verify_repository(void) {
  struct verification run = {};
  bool ok = scan_directory(&run, "");
  free_headings(&run);
  return ok;
}
