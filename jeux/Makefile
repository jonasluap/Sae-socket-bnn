CC = gcc
CFLAGS = -Wall -Wextra -std=c99 -pedantic

test_jeu: test_jeu.c bnn_jeu.c bnn_jeu.h
	$(CC) $(CFLAGS) test_jeu.c bnn_jeu.c -o test_jeu

test: test_jeu
	./test_jeu

clean:
	rm -f test_jeu

.PHONY: test clean
