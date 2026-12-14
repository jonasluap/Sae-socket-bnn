#!/usr/bin/env python3
"""Tests réseau du serveur V1 avec des clients TCP de simulation."""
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



def journal(log):
    return os.pread(log.fileno(), os.fstat(log.fileno()).st_size, 0).decode("utf-8","replace")

def attendre(log, motif, debut=0):
    end=time.monotonic()+5
    while time.monotonic()<end:
        m=re.search(motif,journal(log)[debut:])
        if m: return m
        time.sleep(.02)
    raise AssertionError(motif+"\n"+journal(log)[-2000:])

def flotte(log,debut,titre):
    m=attendre(log,titre+r"\n([\s\S]*?)Cases de bateau restantes : 17",debut)
    rows=re.findall(r"^\s*([A-J])\s+((?:[B.]\s+){9}[B.])\s*$",m[1],re.M)
    cases=[f"{l}{i}" for l,row in rows for i,v in enumerate(row.split(),1) if v=="B"]
    assert len(cases)==17,m[0]
    return cases

def main():
    with tempfile.TemporaryFile() as log:
        proc=subprocess.Popen([str(ROOT/"serveur_v1"),"0"],cwd=ROOT,stdout=log,stderr=subprocess.STDOUT)
        try:
            port=int(attendre(log,r"en écoute sur le port (\d+)")[1])
            with contextlib.ExitStack() as stack:
                p=Peer(port,stack); p.expect("start")
                p.send("2wins"); p.expect("erreur"); p.send("K1"); p.expect("erreur")
                p.sock.sendall(b"A"); p.silent(); p.sock.sendall(b"1\n")
                assert p.read() in ("touche","eau")
                assert p.read().startswith("continue "); p.send("eau")
                p.send("A1"); p.expect("erreur"); p.send("q"); p.closed()
                print("[OK] V1 : fragmentation, invalides, doublon, faux 2wins et abandon")
                for annonce in ("2wins","A1"):
                    debut=len(journal(log))
                    p=Peer(port,stack); p.expect("start")
                    f=flotte(log,debut,"Bateaux du serveur")
                    tirs=set()
                    for coord in [c for c in CASES if c not in f][:17]:
                        p.send(coord); p.expect("eau")
                        msg=p.read(); assert msg.startswith("continue ")
                        tir=msg.split()[1]; assert tir not in tirs; tirs.add(tir)
                        p.send("touche")
                    p.send(annonce); p.closed()
                    attendre(log,r"Le serveur a gagné \(2wins\)" if annonce=="2wins" else "Annonce de victoire attendue",debut)
                    print("[OK] V1 : annonce après 17 touches",annonce)
            debut=len(journal(log))
            with tempfile.TemporaryFile() as cl:
                c=subprocess.Popen(["stdbuf","-oL",str(ROOT/"client_v1"),"127.0.0.1",str(port)],stdin=subprocess.PIPE,stdout=cl,stderr=subprocess.STDOUT)
                try:
                    f=flotte(log,debut,"Bateaux du serveur")
                    c.communicate(("\n".join(f)+"\n").encode(),timeout=20)
                    assert c.returncode==0 and "Vous avez gagné ! (1wins)" in journal(cl),journal(cl)[-2000:]
                finally:
                    if c.poll() is None: c.kill(); c.wait()
            print("[OK] V1 : victoire réelle du client C")
            with socket.socket() as listener,tempfile.TemporaryFile() as cl:
                listener.bind(("127.0.0.1",0)); listener.listen(); listener.settimeout(5)
                c=subprocess.Popen(["stdbuf","-oL",str(ROOT/"client_v1"),"127.0.0.1",str(listener.getsockname()[1])],stdin=subprocess.PIPE,stdout=cl,stderr=subprocess.STDOUT)
                try:
                    conn,_=listener.accept()
                    with conn:
                        conn.settimeout(5)
                        with conn.makefile("rb") as stream:
                            conn.sendall(b"start\n")
                            f=flotte(cl,0,"Mes bateaux")
                            for i,tir in enumerate(f):
                                c.stdin.write((CASES[i]+"\n").encode()); c.stdin.flush()
                                assert stream.readline().decode().strip()==CASES[i]
                                conn.sendall(("eau\ncontinue "+tir+"\n").encode())
                                assert stream.readline()==b"touche\n"
                            assert stream.readline()==b"2wins\n"
                    assert c.wait(timeout=5)==0 and "Le serveur a gagné ! (2wins)" in journal(cl)
                finally:
                    if c.poll() is None: c.kill(); c.wait()
                    c.stdin.close()
            print("[OK] V1 : vraie défaite du client C")
            print("BILAN V1 : 5/5 scénarios réussis")
        finally:
            proc.terminate(); proc.wait(timeout=5)

if __name__=="__main__":
    main()
