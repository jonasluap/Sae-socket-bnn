CC = gcc
CFLAGS = -Wall -Wextra -std=c99 -pedantic

all: client_v2 serveur_v2

client_v2: BNN_client_V2.c jeux/bnn_jeu.c jeux/bnn_jeu.h
	$(CC) $(CFLAGS) BNN_client_V2.c jeux/bnn_jeu.c -o client_v2

serveur_v2: BNN_serveur_V2.c jeux/bnn_jeu.c jeux/bnn_jeu.h
	$(CC) $(CFLAGS) BNN_serveur_V2.c jeux/bnn_jeu.c -o serveur_v2

test:
	$(MAKE) -C jeux test

clean:
	rm -f client_v2 serveur_v2
	$(MAKE) -C jeux clean

.PHONY: all test clean

.PHONY: test-v2
test-v2: all test
	python3 tests/test_v2.py
