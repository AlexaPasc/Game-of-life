CC      := gcc-15
CFLAGS  := -std=c11 -Wall -Wextra -O2 -g

.PHONY: all test clean

all: life life_tb

life: main.c life.c life.h
	$(CC) $(CFLAGS) main.c life.c -o life

life_tb: life_tb.c life.c life.h
	$(CC) $(CFLAGS) life_tb.c life.c -o life_tb

test: life_tb
	./life_tb

clean:
	rm -f life life_tb