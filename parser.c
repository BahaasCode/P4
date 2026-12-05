#include "parser.h"
#include <string.h>
#include <limits.h>

/* 
Turns a stream of bytes arriving on a socket into individual messages. 
"must be careful not to block when it has already received a complete message"
"should also not assume that each call to read() will result in exactly one message"
*/

static const struct { const char *code; enum msg_type type; int nfields; } 
kinds[] = {
    { "LI", MSG_LI, 0 },
    { "OP", MSG_OP, 3 },
    { "CL", MSG_CL, 1 },
    { "RD", MSG_RD, 2 },
    { "RE", MSG_RD, 2 },
    { "WR", MSG_WR, 3 },
};


//returns OK if a complete message was parsed
int parse_uint(const struct field *f, unsigned long *out) {
    unsigned long value = 0;
    if (!f->len) return -1;
    for (size_t i = 0; i < f->len; i++) {
        unsigned char c = f->p[i];
        if (c < '0' || c > '9' || value > (ULONG_MAX - (c-'0')) / 10)
            return -1;
        value = value * 10 + c - '0';
    }
    *out = value;
    return 0;
}

enum parse_status parse_message(const char *buf, size_t n, struct message *m, size_t *used) {
    *used = 0;
    if (n < 3) return PARSE_INCOMPLETE;
    if (buf[2] != '|') return PARSE_BAD;
    size_t k;
    for (k = 0; k < sizeof(kinds)/sizeof(kinds[0]); k++)
        if (!memcmp(buf, kinds[k].code, 2)) break;
    if (k == sizeof(kinds)/sizeof(kinds[0])) return PARSE_BAD;
    m->type = kinds[k].type;
    m->nfields = kinds[k].nfields;
    size_t pos = 3;
    for (int i = 0; i < m->nfields; i++) {
        size_t len;
        if (m->type == MSG_WR && i == 2) {
            unsigned long count;
            if (parse_uint(&m->fields[1], &count)) return PARSE_BAD;
            if (count >= n - pos) return PARSE_INCOMPLETE;
            len = count;
            if (buf[pos + len] != '|') {
                *used = pos + len + 1;
                return PARSE_BAD;
            }
        } else {
            const char *end = memchr(buf + pos, '|', n - pos);
            if (!end) return PARSE_INCOMPLETE;
            len = end - (buf + pos);
        }
        m->fields[i] = (struct field){buf + pos, len};
        pos += len + 1;
    }
    *used = pos;
    return PARSE_OK;
}