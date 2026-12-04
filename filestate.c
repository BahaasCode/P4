#include <pthread.h>
#include <stdlib.h>
#include <string.h>
#include "filestate.h"

struct entry {
    char *name;
    int readers;
    int writer;            //0 or 1, whether a writer is present
    struct entry *next;
};


