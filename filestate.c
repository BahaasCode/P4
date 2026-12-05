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


static struct entry *head;
static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;


static struct entry *find ( const char *name)
{
    for( struct entry *e = head; e; e = e->next )
        if (strcmp(e->name, name) == 0)
            return e;
    return NULL;
}



int fs_acquire(const char *name, int writing){
    pthread_mutex_lock(&lock);

    struct entry *e = find(name);
    if (!e) {
        e = malloc(sizeof(struct entry));
        if (!e) {
            pthread_mutex_unlock(&lock);
            return E_FILEERR;
        }
        e->name = strdup(name);
        if (!e->name) {
            free(e);
            pthread_mutex_unlock(&lock);
            return E_FILEERR;
        }
        e->readers = 0;
        e->writer = 0;
        e->next = head;
        head = e;
    }

    if (writing) {
        if (e->writer) {
            pthread_mutex_unlock(&lock);
            return E_OPEN_WRITE; // 14: someone is already writing
        }
        if (e->readers > 0) {
            pthread_mutex_unlock(&lock);
            return E_OPEN_READ;  // 13: open for reading, cannot write
        }
        e->writer = 1;
    } else {
        if (e->writer) {
            pthread_mutex_unlock(&lock);
            return E_OPEN_WRITE; // 14: open for writing, cannot read
        }
        e->readers++;
    }

    pthread_mutex_unlock(&lock);
    return 0; // success (yippie)
}


void fs_release (const char *name, int writing) {
    pthread_mutex_lock(&lock);
    struct entry **p = &head;
    while (*p && strcmp((*p)->name, name) != 0)
        p = &(*p)->next;
    struct entry *e = *p;
    if (e) {
        if (writing) e->writer = 0;
        else if (e->readers > 0) e->readers--;
        if (!e->writer && !e->readers) {
            *p = e->next;
            free(e->name);
            free(e);
        }
    }
    pthread_mutex_unlock(&lock);
}


char fs_status (const char *name) {
    pthread_mutex_lock(&lock);
    struct entry *e = find(name);
    char status = '-';
    if (e) {
        if (e->writer) status = 'w';
        else if (e->readers > 0) status = 'r';
    }
    pthread_mutex_unlock(&lock);
    return status;
}