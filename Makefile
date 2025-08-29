CC = gcc
CFLAGS = -Wall -g -Iinclude
LDFLAGS =

all: folders dserver dclient

dserver: bin/dserver

dclient: bin/dclient

folders:
		@mkdir -p src include obj bin tmp

bin/dserver: obj/dserver.o
		$(CC) $(LDFLAGS) $^ -o $@ `pkg-config --libs --cflags glib-2.0`

bin/dclient: obj/dclient.o
		$(CC) $(LDFLAGS) $^ -o $@ `pkg-config --libs --cflags glib-2.0`

obj/%.o: src/%.c
		$(CC) $(CFLAGS) -c $< -o $@ `pkg-config --libs --cflags glib-2.0`

clean:
		rm -f obj/* tmp/* bin/* fifo_*