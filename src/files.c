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
#include <windows.h>
#else
#include <dirent.h>
#include <sys/stat.h>
#endif

enum kind { MISSING, REGULAR, DIRECTORY, REDIRECT, UNREADABLE };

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

static int hex_digit(char c) {
  if (c >= '0' && c <= '9')
    return c - '0';
  if (c >= 'a' && c <= 'f')
    return c - 'a' + 10;
  if (c >= 'A' && c <= 'F')
    return c - 'A' + 10;
  return -1;
}

// Decode only the path. Encoded slashes and dots participate in boundary
// checks.
static bool decode_path(char *out, const char *url) {
  while (*url && *url != '#' && *url != '?') {
    char c = *url++;
    if (c == '%' && url[0] && url[1]) {
      int hi = hex_digit(url[0]);
      int lo = hex_digit(url[1]);
      if (hi >= 0 && lo >= 0) {
        c = (char)(hi * 16 + lo);
        url += 2;
      }
    }
    if (c == '\0' || c == ':')
      return false;
    *out++ = c == '\\' ? '/' : c;
  }
  *out = '\0';
  return true;
}

// Check each component before descending. Following a junction or symbolic
// link could escape the checkout or access a share.
static const char *resolve_path(char *path, char *part) {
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

const char *check_path(const struct document *doc, const char *url) {
  const char *source = doc->path;
  size_t size = strlen(url) + 1;
  char *decoded = allocate(size);
  if (!decode_path(decoded, url)) {
    free(decoded);
    return "invalid local path";
  }
  const char *slash = strrchr(source, '/');
  size_t base = slash && *decoded != '/' ? (size_t)(slash - source) : 0;
  char *path = allocate(base + size + 1);
  for (size_t i = 0; i < base; ++i)
    path[i] = source[i];
  path[base] = '\0';
  const char *error = resolve_path(path, decoded);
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

static bool read_document(const char *path) {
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
    const struct document doc = {.path = path, .text = text, .length = length};
    ok = verify_markdown(&doc);
  } else {
    diagnostic("%s: cannot read document\n", path);
  }
  free(text);
  return ok;
}

static bool scan_directory(const char *dir);

static bool visit(const char *dir, const char *name) {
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
      ok = scan_directory(path);
  } else if (kind == REGULAR && !docs) {
    if (markdown)
      ok = read_document(path);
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

static bool scan_directory(const char *dir) {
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
      } else if (!visit(dir, name)) {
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
      if (!visit(dir, entry->d_name))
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

bool verify_repository(void) { return scan_directory(""); }
