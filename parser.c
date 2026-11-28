#include "parser.h"
#include <string.h>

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
    if (f->len == 0 || f->len > 20) return -1; // too long for a 64-bit integer

    char buf[21];
    memcpy(buf, f->p, f->len);
    buf[f->len] = '\0'; //null terminate
    char *endptr;
    unsigned long val = strtoul(buf, &endptr, 10);

    if (endptr != buf + f->len) return -1; // not all characters were consumed

    *out = val;
    return 0;
}

enum parse_status parse_message(const char *buf, size_t n, struct message *m, size_t *used) {
    if (n < 3) return PARSE_INCOMPLETE; // need at least 3 bytes for the message type

    if (buf[2] != '|') return PARSE_BAD; 

    // Check for a valid message type
    for (size_t i = 0; i < sizeof(kinds)/sizeof(kinds[0]); ++i) {
        if (strncmp(buf, kinds[i].code, 2) == 0) {
            m->type = kinds[i].type;
            m->nfields = kinds[i].nfields;
            break;
        }
    }

    // If no valid message type was found
    if (m->nfields == 0 && m->type != MSG_LI) {
        return PARSE_BAD;
    }

    int k = -1;

    // parse fields based on the expected number of fields
    const char *p = buf + 2; // Move past the message type
    size_t remaining = n - 2;
    for(int i = 0; i < m->nfields; ++i) {
        if (remaining == 0) return PARSE_INCOMPLETE;

        const char *field_start = p;
        while (remaining > 0 && *p != ' ' && *p != '\n'){
            p++;
            remaining--;
        }

        m->fields[i].p = field_start;
        m->fields[i].len = p - field_start;

        if(remaining > 0 && *p == ' '){
            p++; // Skip the space
            remaining--;
        }
    }

    *used = p - buf; // Total bytes consumed
    return PARSE_OK;
}