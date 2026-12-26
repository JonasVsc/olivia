#include "verify.h"
#include <stdio.h>
#include <string.h>

int main(int argc, char **argv) {
  if (argc != 2 || strcmp(argv[1], "verify") != 0) {
    fputs("Usage: olivia verify\n", stderr);
    return 2;
  }
  if (!verify_repository()) {
    fputs("Verification failed.\n", stderr);
    return 1;
  }
  puts("Local paths and headings verified.");
  return 0;
}
