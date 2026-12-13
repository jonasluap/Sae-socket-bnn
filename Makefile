CC = gcc
CFLAGS = -Wall -Wextra -std=c99 -pedantic

all: client_v3 serveur_v3

serveur_v3: BNN_serveur_V3.c jeux/bnn_jeu.c jeux/bnn_jeu.h
	$(CC) $(CFLAGS) BNN_serveur_V3.c jeux/bnn_jeu.c -o serveur_v3

client_v3: BNN_client_V3.c jeux/bnn_jeu.c jeux/bnn_jeu.h
	$(CC) $(CFLAGS) BNN_client_V3.c jeux/bnn_jeu.c -o client_v3

test:
	$(MAKE) -C jeux test

test-v3: serveur_v3 client_v3 test
	python3 tests/test_v3.py

clean:
	rm -f client_v3 serveur_v3
	$(MAKE) -C jeux clean

.PHONY: all test test-v3 clean
