#include <stdio.h>

int main(void) {
  char line[65536];
  while (fgets(line, sizeof line, stdin)) {
    (void)line;
  }
  return 0;
}
