#include "verify.h"
#include <stdio.h>
#include <string.h>

int main(int argc, char **argv) {
  bool context = argc == 2 && !strcmp(argv[1], "context");
  if (!context && (argc != 2 || strcmp(argv[1], "verify") != 0)) {
    fputs("Usage: olivia verify | context\n", stderr);
    return 2;
  }
  if (!(context ? verify_context() : verify_repository())) {
    fputs("Verification failed.\n", stderr);
    return 1;
  }
  puts(context ? "Eight context paths verified."
               : "Local paths and headings verified.");
  return 0;
}
