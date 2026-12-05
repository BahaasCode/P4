#ifndef FILESTATE_H
#define FILESTATE_H

//error codes
#define E_UNKNOWN   0
#define E_MALFORMED 1
#define E_FILEERR   10
#define E_NOTFOUND  11
#define E_NOTOPEN   12
#define E_OPEN_READ 13
#define E_OPEN_WRITE 14


int  fs_acquire(const char *name, int writing);


void fs_release(const char *name, int writing);


char fs_status(const char *name);

#endif