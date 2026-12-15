#include <stdio.h>

#include "bytes.h"
#include "commands.h"

int main(void) {
    Buf input;
    buf_init(&input);
    uint8_t chunk[65536];
    size_t n;
    while ((n = fread(chunk, 1, sizeof chunk, stdin)) > 0) {
        buf_append(&input, chunk, n);
    }
    Buf out;
    buf_init(&out);
    run_script((const char *)input.data, input.len, &out);
    if (out.len > 0) {
        fwrite(out.data, 1, out.len, stdout);
    }
    buf_free(&out);
    buf_free(&input);
    return 0;
}
