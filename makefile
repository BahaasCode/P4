CC = gcc
CFLAGS = -std=gnu11 -Wall -Wextra -g -pthread
LDFLAGS = -pthread

nfsd: nfsd.o parser.o filestate.o
	$(CC) $(LDFLAGS) -o $@ $^

nfsd.o: nfsd.c parser.h filestate.h
parser.o: parser.c parser.h
filestate.o: filestate.c filestate.h

.PHONY: clean test
clean:
	rm -f nfsd *.o

# test: nfsd
# 	python3 test_client.py