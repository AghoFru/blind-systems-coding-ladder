#ifndef ERRORS_H
#define ERRORS_H

#include <stddef.h>

/* The kind is not printed, but callers use it to tell user mistakes from internal failures. */
typedef enum { ERR_SYNTAX, ERR_CATALOG, ERR_TYPE, ERR_RUNTIME } ErrKind;

/* Records the error of the failed operation and returns 1, so callers can `return err_set()`. */
#if defined(__GNUC__)
__attribute__((format(printf, 2, 3)))
#endif
int err_set(ErrKind kind, const char *fmt, ...);
ErrKind err_kind(void);
/* The message is length-tracked because a quoted input byte may itself be NUL. */
const char *err_msg(size_t *len);
void err_free(void);

#endif
