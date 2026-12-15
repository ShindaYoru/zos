CFLAGS  = -Wall -Wextra -pthread

all: rw cond

rw: rw.o
	cc -pthread rw.o -o rw

rw.o: rw.c
	cc $(CFLAGS) -c rw.c -o rw.o

cond: cond.o
	cc -pthread cond.o -o cond

cond.o: cond.c
	cc $(CFLAGS) -c cond.c -o cond.o

clean:
	rm -f rw rw.o cond cond.o

.PHONY: clean
