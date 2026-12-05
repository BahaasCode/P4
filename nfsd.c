#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <pthread.h>
#include <dirent.h>
#include <sys/stat.h>
#include <sys/socket.h>
#include <netdb.h>
#include <stdint.h>
#include "parser.h"
#include "filestate.h"

struct open_file {
    unsigned long id;
    int fd, writing;
    char *name;
    struct open_file *next;
};
static int root;

static int write_all(int fd, const void *data, size_t n) {
    const char *p = data;
    while (n) {
        ssize_t count = write(fd, p, n);
        if (count < 0 && errno == EINTR) continue;
        if (count <= 0) return -1;
        p += count;
        n -= count;
    }
    return 0;
}
static int error_reply(int sock, int code) {
    char buf[16];
    int n = snprintf(buf, sizeof(buf), "ER|%02d|", code);
    return write_all(sock, buf, n);
}
static int text_reply(int sock, const char *data, size_t len) {
    char header[64];
    int n = snprintf(header, sizeof(header), "TX|%zu|", len);
    if (write_all(sock, header, n) || write_all(sock, data, len)) return -1;
    return write_all(sock, "|", 1);
}
static struct open_file **find_file(struct open_file **head, unsigned long id) {
    while (*head && (*head)->id != id) head = &(*head)->next;
    return head;
}
static void close_file(struct open_file **p) {
        struct open_file *f = *p;
        *p  = f->next;
        close(f->fd);
        fs_release(f->name, f->writing);
        free(f->name);
        free(f);
}
static int list_files (int sock) {
    int fd = openat(root, ".", O_RDONLY | O_DIRECTORY);
        if (fd < 0) return error_reply(sock, E_FILEERR);
        DIR *dir = fdopendir(fd);
        if (!dir) { close(fd); return error_reply(sock, E_FILEERR); }
        char *body = NULL;
        size_t len = 0;
        struct dirent *e;
        while ((e = readdir(dir))) {
            struct stat st;
            if (fstatat(root, e->d_name, &st, AT_SYMLINK_NOFOLLOW) || !S_ISREG(st.st_mode)) continue;
            size_t name_len = strlen(e->d_name);
            char *tmp = realloc(body, len + name_len + 3);
            if (!tmp) { free(body); closedir(dir); return error_reply(sock, E_FILEERR); }
            body = tmp;
            body[len++] = fs_status(e->d_name);
            body[len++] = ' ';
            memcpy(body + len, e->d_name, name_len);
            len += name_len;
            body[len++] = '\n';
}
closedir(dir);
    int result = text_reply(sock, body, len);
    free(body);
    return result;
}
static int handle(int sock, struct open_file **head, struct message *m) {
    unsigned long id, count;
    if (m->type == MSG_LI) return list_files(sock);
    if (m->type == MSG_OP) {
        struct field mode = m->fields[0], name = m->fields[2];
        if (mode.len != 1 || (mode.p[0] != 'R' && mode.p[0] != 'W') ||
            parse_uint(&m->fields[1], &id) || !name.len ||
            memchr(name.p, '/', name.len) || memchr(name.p, '\0', name.len))
            return error_reply(sock, E_MALFORMED);
        if (*find_file(head, id)) return error_reply(sock, E_MALFORMED);
        char *filename = strndup(name.p, name.len);
        struct open_file *f = malloc(sizeof(*f));
if (!filename || !f) { free(filename); free(f); return error_reply(sock, E_FILEERR); }
        if (!strcmp(filename, ".") || !strcmp(filename, "..")) {
            free(filename); free(f); return error_reply(sock, E_MALFORMED);
        }
        int writing = mode.p[0] == 'W';
        int err = fs_acquire(filename, writing);
        if (err) { free(filename); free(f); return error_reply(sock, err); }
        int fd = openat(root, filename, (writing ? O_WRONLY | O_CREAT | O_TRUNC : O_RDONLY) | O_NOFOLLOW | O_NONBLOCK, 0666);
        if (fd < 0) {
            err = errno == ENOENT ? E_NOTFOUND : E_FILEERR;
            fs_release(filename, writing); free(filename); free(f);
            return error_reply(sock, err);
        }
        struct stat st;
        if (fstat(fd, &st) || !S_ISREG(st.st_mode)) {
            close(fd); fs_release(filename, writing); free(filename); free(f);
            return error_reply(sock, E_FILEERR);
        }
        *f = (struct open_file){id, fd, writing, filename, *head};
        *head = f;
        return write_all(sock, "OK|", 3);
}
if (parse_uint(&m->fields[0], &id)) return error_reply(sock, E_MALFORMED);
if (m->type != MSG_CL && parse_uint(&m->fields[1], &count)) return error_reply(sock, E_MALFORMED);
struct open_file **p = find_file(head, id);
if (!*p) return error_reply(sock, E_NOTOPEN);
struct open_file *f = *p;
if (m->type == MSG_CL) {
    close_file(p);
    return write_all(sock, "OK|", 3);
    }
if (m->type == MSG_WR) {
    if (!f->writing) return error_reply(sock, E_OPEN_READ);
        if (write_all(f->fd, m->fields[2].p, m->fields[2].len)) return error_reply(sock, E_FILEERR);
        return write_all(sock, "OK|", 3);
    }
    if (f->writing) return error_reply(sock, E_OPEN_WRITE);
    // A read may return fewer bytes than requested.
    char data[65536];
    size_t wanted = count > sizeof(data) ? sizeof(data) : count;
    ssize_t got;
    do { got = read(f->fd, data, wanted); } while (got < 0 && errno == EINTR);
    if (got < 0) return error_reply(sock, E_FILEERR);
    return text_reply(sock, data, got);
}
static void *client(void *arg) {
    int sock = *(int *)arg;
    free(arg);
    struct open_file *head = NULL;
    size_t cap = 4096, len = 0;
    char *buf = malloc(cap);
    if (!buf) goto done;
    for (;;) {
        struct message m;
        size_t used;
        enum parse_status status = parse_message(buf, len, &m, &used);
        if (status == PARSE_BAD) {
            if (error_reply(sock, E_MALFORMED)) break;
            // unknown framing cannot be recovered reliably.
            if (!used) break;
         } else if (status == PARSE_OK) {
            if (handle(sock, &head, &m)) break;
        } else { 
            if (len == cap) {
                if (cap > SIZE_MAX / 2) break;
                char *tmp = realloc(buf, cap * 2);
                if (!tmp) break;
                buf = tmp; cap *= 2;
            }
         ssize_t n = read(sock, buf + len, cap - len);
            if (n < 0 && errno == EINTR) continue;
            if (n <= 0) { if (n == 0 && len) error_reply(sock, E_MALFORMED); break; }
            len += n;
            continue;
        }
        len -= used;
        memmove(buf, buf + used, len);
    }
    free(buf);
done:
    while (head) close_file(&head);
    close(sock);
    return NULL;
}
int main(int argc, char *argv[]) {
    if (argc != 3) {
        fprintf(stderr, "Usage: %s port directory\n", argv[0]); return 1;
    }
    struct field portr = {argv[1], strlen(argv[1])};
    unsigned long num;
    if (parse_uint(&portr, &num) || num > 65535) {
        fprintf(stderr, "Invalid port: %s\n", argv[1]); return 1;
    }
    root = open(argv[2], O_RDONLY | O_DIRECTORY);
    if (root < 0) {
        perror("open directory"); return 1;
    }
    signal(SIGPIPE, SIG_IGN);
    struct addrinfo hints = {0}, *res;
    hints.ai_family = AF_UNSPEC;
    hints.ai_socktype = SOCK_STREAM;
    hints.ai_flags = AI_PASSIVE;
    int rc = getaddrinfo(NULL, argv[1], &hints, &res);
    if (rc) {
        fprintf(stderr, "getaddrinfo: %s\n", gai_strerror(rc)); close(root); return 1;
    }
    int listener = -1;
    for (struct addrinfo *a = res; a; a = a->ai_next) {
        listener = socket(a->ai_family, a->ai_socktype, a->ai_protocol);
        if (listener < 0) continue;
        int yes = 1;
        setsockopt(listener, SOL_SOCKET, SO_REUSEADDR, &yes, sizeof(yes));
        if (!bind(listener, a->ai_addr, a->ai_addrlen) && !listen(listener, 64)) break;
        close(listener); listener = -1;
    }
    freeaddrinfo(res);
    if (listener < 0) {
        perror("listen"); close(root); return 1;
    }
    for (;;) {
        int sock = accept(listener, NULL, NULL);
        if (sock <0) {
            if (errno == EINTR) continue;
            perror("accept"); break;
        }
        int *arg = malloc(sizeof(*arg));
        if (!arg) { 
            close(sock); break; 
        }
        *arg = sock;
        pthread_t tid;
        if (pthread_create(&tid, NULL, client, arg)) {
            free(arg); close(sock);
        } else {
            pthread_detach(tid);
        }
    }
    close(listener); close(root);
    return 1;
}