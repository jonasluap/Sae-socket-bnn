#!/usr/bin/env python3
"""Tests réseau du serveur V0 avec des clients TCP de simulation."""
import contextlib
import os
import re
import select
import socket
import subprocess
import tempfile
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
CASES = [f"{l}{c}" for l in "ABCDEFGHIJ" for c in range(1, 11)]


class Peer:
    def __init__(self, port, pile):
        self.sock = socket.create_connection(("127.0.0.1", port), timeout=5)
        pile.callback(self.sock.close)
        self.buf = b""

    def send(self, message):
        self.sock.sendall((message + "\n").encode("ascii"))

    def read(self):
        while b"\n" not in self.buf:
            data = self.sock.recv(4096)
            if not data:
                raise AssertionError("Connexion fermée avant le message attendu")
            self.buf += data
        line, self.buf = self.buf.split(b"\n", 1)
        return line.decode("ascii")

    def expect(self, attendu):
        recu = self.read()
        if recu != attendu:
            raise AssertionError(f"Attendu {attendu!r}, reçu {recu!r}")

    def silent(self):
        if self.buf or select.select([self.sock], [], [], 0.15)[0]:
            raise AssertionError("Message inattendu")

    def closed(self):
        if self.buf:
            raise AssertionError(f"Données inattendues avant fermeture : {self.buf!r}")
        try:
            if self.sock.recv(1):
                raise AssertionError("La connexion aurait dû être fermée")
        except ConnectionResetError:
            pass



def main():
    with tempfile.TemporaryFile() as log:
        proc = subprocess.Popen([str(ROOT / "serveur_v0"), "0"], cwd=ROOT, stdout=log, stderr=subprocess.STDOUT)
        try:
            end = time.monotonic() + 5
            while time.monotonic() < end:
                data = os.pread(log.fileno(), os.fstat(log.fileno()).st_size, 0).decode()
                m = re.search(r"en écoute sur le port (\d+)", data)
                if m: break
                assert proc.poll() is None, data
                time.sleep(.02)
            else: raise AssertionError("Serveur non prêt")
            port = int(m.group(1))
            with contextlib.ExitStack() as stack:
                p = Peer(port, stack)
                p.expect("start")
                p.send("K1"); p.expect("erreur")
                p.sock.sendall(b"A"); p.silent(); p.sock.sendall(b"1\n")
                tirs = [p.read()]
                for case in CASES[1:] + CASES[:5]:
                    p.send(case); tirs.append(p.read())
                assert set(tirs[:100]) == set(CASES)
                assert len(set(tirs[100:])) == 5 and all(c in CASES for c in tirs)
                p.send("q"); p.closed()
                print("[OK] V0 : fragmentation, invalide, 105 tours et remise à zéro")
                p = Peer(port, stack); p.expect("start"); p.sock.close()
                p = Peer(port, stack); p.expect("start"); p.send("q"); p.closed()
                print("[OK] V0 : déconnexion et reconnexion")
            entree = "K1\nA1\nA1\n" + "\n".join(CASES[1:] + CASES[:5]) + "\nq\n"
            c = subprocess.run([str(ROOT / "client_v0"), "127.0.0.1", str(port)], input=entree, text=True, capture_output=True, timeout=20)
            assert c.returncode == 0, c.stderr
            assert c.stdout.count("Case jouée par le serveur :") == 105, c.stdout[-2000:]
            print("[OK] V0 : vrais client et serveur C, validation de saisie et 105 tours")
            print("BILAN V0 : 3/3 scénarios réussis")
        finally:
            proc.terminate(); proc.wait(timeout=5)

if __name__ == "__main__":
    main()
