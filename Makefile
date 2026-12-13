CC     ?= gcc
CFLAGS ?= -std=c11 -Wall -Wextra -O2

snake: snake.c
	$(CC) $(CFLAGS) snake.c -o snake

run: snake
	./snake

clean:
	rm -f snake snake_highscore.txt

.PHONY: run clean
