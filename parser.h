#ifndef PARSER_H
#define PARSER_H

#include <stddef.h>

#define MAX_TOKENS 3
#define MAX_TOKEN_LENGTH 4096
#define MAX_WRITE_LENGTH (16u << 20)


enum parse_status { PARSE_OK, PARSE_INCOMPLETE, PARSE_BAD };
enum msg_type     { MSG_LI, MSG_OP, MSG_CL, MSG_RD, MSG_WR };

//view into callers buffer, not null-terminated, not necessarily aligned, not necessarily valid UTF-8
struct field {
    const char *p;
    size_t len;
};

struct message {
    enum msg_type type;
    int nfields;
    struct field fields[MAX_TOKENS];
};

enum parse_status parse_message(const char *buf, size_t n, struct message *m, size_t *used);

//0 on success, -1 on failure
int parse_uint(const struct field *f, unsigned long *out);

#endif // PARSER_H
