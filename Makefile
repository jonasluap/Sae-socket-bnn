CC = gcc
CFLAGS = -Wall -Wextra -std=c99 -pedantic

all: client_v34 serveur_v34

serveur_v34: BNN_serveur_V34.c jeux/bnn_jeu.c jeux/bnn_jeu.h
	$(CC) $(CFLAGS) BNN_serveur_V34.c jeux/bnn_jeu.c -o serveur_v34

client_v34: BNN_client_V34.c jeux/bnn_jeu.c jeux/bnn_jeu.h
	$(CC) $(CFLAGS) BNN_client_V34.c jeux/bnn_jeu.c -o client_v34

test:
	$(MAKE) -C jeux test

test-v34: serveur_v34 client_v34 test
	python3 tests/test_v34.py

clean:
	rm -f client_v34 serveur_v34
	$(MAKE) -C jeux clean

.PHONY: all test test-v34 clean
