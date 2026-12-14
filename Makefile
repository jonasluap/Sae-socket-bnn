CC = gcc
CFLAGS = -Wall -Wextra -std=c99 -pedantic

all: client_v0 serveur_v0

client_v0: BNN_client_V0.c jeux/bnn_jeu.c jeux/bnn_jeu.h
	$(CC) $(CFLAGS) BNN_client_V0.c jeux/bnn_jeu.c -o client_v0

serveur_v0: BNN_serveur_V0.c jeux/bnn_jeu.c jeux/bnn_jeu.h
	$(CC) $(CFLAGS) BNN_serveur_V0.c jeux/bnn_jeu.c -o serveur_v0

test:
	$(MAKE) -C jeux test

clean:
	rm -f client_v0 serveur_v0
	$(MAKE) -C jeux clean

.PHONY: all test clean

.PHONY: test-v0
test-v0: all test
	python3 tests/test_v0.py
