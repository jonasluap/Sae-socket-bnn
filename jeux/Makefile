CC = gcc
CFLAGS = -Wall -Wextra -std=c99 -pedantic

# Programme de test du module de jeu (sans réseau)
test_jeu: test_jeu.c bnn_jeu.c bnn_jeu.h
	$(CC) $(CFLAGS) test_jeu.c bnn_jeu.c -o test_jeu

# Lance les tests automatiques
test: test_jeu
	./test_jeu auto

clean:
	rm -f test_jeu test_jeu.exe

.PHONY: test clean
