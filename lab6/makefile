CFLAGS  = -Wall -Wextra -pthread

all: sem sender receiver

sem: sem.o
	cc -pthread sem.o -o sem

sem.o: sem.c
	cc $(CFLAGS) -c sem.c -o sem.o

sender: sender.o
	cc sender.o -o sender

sender.o: sender.c
	cc $(CFLAGS) -c sender.c -o sender.o

receiver: receiver.o
	cc receiver.o -o receiver

receiver.o: receiver.c
	cc $(CFLAGS) -c receiver.c -o receiver.o

clean:
	rm -f sem sem.o sender sender.o receiver receiver.o

.PHONY: clean
