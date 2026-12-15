#include <stdio.h>
#include <stdlib.h>

int main(void) {
    char buf[4096];
    while (fread(buf, 1, sizeof buf, stdin) > 0) {
    }
    return 0;
}
