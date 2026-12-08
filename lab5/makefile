CFLAGS  = -Wall -Wextra -pthread

all: mtx

mtx: mtx.o
	cc -pthread mtx.o -o mtx

mtx.o: mtx.c
	cc $(CFLAGS) -c mtx.c -o mtx.o

clean:
	rm -f mtx mtx.o

.PHONY: clean
