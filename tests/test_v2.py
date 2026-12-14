#!/usr/bin/env python3
"""Tests réseau du serveur V2 avec des clients TCP de simulation."""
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


def players(port, pile):
    j1 = Peer(port, pile)
    j1.expect("attente")
    j1.silent()
    j2 = Peer(port, pile)
    j1.expect("start 1")
    j2.expect("start 2")
    return j1, j2


def shot(players_, joueur, coord, result, fragment=False):
    tireur = players_[joueur - 1]
    vise = players_[2 - joueur]
    if fragment:
        tireur.sock.sendall(coord[:1].encode("ascii"))
        vise.silent()
        tireur.sock.sendall((coord[1:] + "\n").encode("ascii"))
    else:
        tireur.send(coord)
    vise.expect(f"continue {coord}")
    vise.send(result)
    tireur.expect(result)
class ClientC:
    """Véritable client V2, piloté via son entrée et son journal."""
    def __init__(self, port, pile):
        self.log = pile.enter_context(tempfile.TemporaryFile())
        self.proc = subprocess.Popen(
            ["stdbuf", "-o0", str(ROOT / "client_v2"), "127.0.0.1", str(port)],
            cwd=ROOT, stdin=subprocess.PIPE, stdout=self.log,
            stderr=subprocess.STDOUT)
        self.position = 0
        pile.callback(self.close)

    def journal(self):
        return os.pread(self.log.fileno(), os.fstat(self.log.fileno()).st_size, 0).decode("utf-8", errors="replace")

    def wait_text(self, texte):
        deadline = time.monotonic() + 8
        while time.monotonic() < deadline:
            journal = self.journal()
            pos = journal.find(texte, self.position)
            if pos >= 0:
                debut = self.position
                self.position = pos + len(texte)
                return journal[debut:self.position]
            if self.proc.poll() is not None:
                break
            time.sleep(0.01)
        raise AssertionError(f"Client C : texte absent {texte!r}\n{self.journal()[-2500:]}")

    def send(self, texte):
        self.proc.stdin.write((texte + "\n").encode("ascii"))
        self.proc.stdin.flush()

    def flotte(self):
        self.wait_text("Mes bateaux")
        grille = self.wait_text("Cases de bateau restantes : 17 / 17")
        lignes = re.findall(r"^\s*([A-J])\s+((?:[B.]\s+){9}[B.])\s*$", grille, re.M)
        assert [l for l, _ in lignes] == list("ABCDEFGHIJ"), "Grille initiale illisible"
        cases = [f"{l}{i}" for l, ligne in lignes
                 for i, v in enumerate(ligne.split(), 1) if v == "B"]
        assert len(cases) == 17, "Flotte incorrecte"
        return cases

    def close(self):
        if self.proc.poll() is None:
            self.proc.kill()
        self.proc.wait(timeout=3)
        self.proc.stdin.close()



def test_clients(port, gagnant):
    with contextlib.ExitStack() as pile:
        a=ClientC(port,pile); a.wait_text("En attente d'un adversaire")
        b=ClientC(port,pile)
        a.wait_text("vous êtes le joueur 1"); b.wait_text("vous êtes le joueur 2")
        joueurs=[a,b]; flottes=[a.flotte(),b.flotte()]
        plans=[iter(flottes[1] if gagnant==1 else [c for c in CASES if c not in flottes[1]]),
               iter(flottes[0] if gagnant==2 else [c for c in CASES if c not in flottes[0]])]
        for tour in range(1,18):
            for i,client in enumerate(joueurs):
                client.wait_text("Votre tir (ex : B7, q pour quitter) : ")
                coord=next(plans[i]); client.send(coord)
                client.wait_text(f"Votre tir en {coord} : "+("touché !" if i+1==gagnant else "à l'eau."))
                if tour==17 and i+1==gagnant:
                    client.wait_text(f"Vous avez gagné ! ({gagnant}wins)")
                    joueurs[1-i].wait_text(f"Votre flotte est coulée, l'adversaire a gagné. ({gagnant}wins)")
                    assert all(p.proc.wait(timeout=5)==0 for p in joueurs)
                    return
        raise AssertionError("Partie non terminée")

def test_protocole(port):
    with contextlib.ExitStack() as pile:
        a,b=players(port,pile)
        a.send("K1"); a.expect("erreur")
        shot((a,b),1,"B7","touche",fragment=True)
        shot((a,b),2,"B7","eau")
        a.send("B7"); a.expect("erreur")
        shot((a,b),1,"C3","eau")
        b.send("q"); a.expect("abandon"); a.closed(); b.closed()

def test_depart(port):
    with contextlib.ExitStack() as pile:
        p=Peer(port,pile); p.expect("attente"); p.sock.close()
        a,b=players(port,pile); b.sock.close(); a.expect("abandon"); a.closed()
        a,b=players(port,pile); a.send("q"); b.expect("abandon"); b.closed()

def test_invalide(port):
    with contextlib.ExitStack() as pile:
        for msg in ("inconnu", "B2"):
            a,b=players(port,pile)
            a.send("A1"); b.expect("continue A1"); b.send(msg); a.expect("abandon"); a.closed()
        a,b=players(port,pile); a.sock.sendall(b"A\x001\n"); b.expect("abandon"); b.closed()
        a,b=players(port,pile)
        for i in range(17):
            shot((a,b),1,CASES[i],"touche")
            if i<16: shot((a,b),2,CASES[i],"eau")
        b.send("2wins"); a.expect("abandon"); a.closed()

def test_q(port):
    with contextlib.ExitStack() as pile:
        a=ClientC(port,pile); a.wait_text("En attente d'un adversaire")
        b=ClientC(port,pile); a.wait_text("Votre tir (ex : B7, q pour quitter) : ")
        a.send("q"); a.wait_text("Vous avez quitté la partie."); b.wait_text("Votre adversaire a quitté la partie.")
        assert a.proc.wait(timeout=5)==b.proc.wait(timeout=5)==0

def main():
    with tempfile.TemporaryFile() as log:
        proc=subprocess.Popen([str(ROOT/"serveur_v2"),"0"],cwd=ROOT,stdout=log,stderr=subprocess.STDOUT)
        try:
            end=time.monotonic()+5
            while time.monotonic()<end:
                data=os.pread(log.fileno(),os.fstat(log.fileno()).st_size,0).decode()
                m=re.search(r"en écoute sur le port (\d+)",data)
                if m: break
                assert proc.poll() is None,data
                time.sleep(.02)
            else: raise AssertionError("Serveur non prêt")
            port=int(m.group(1))
            tests=[("Victoire réelle J1",lambda:test_clients(port,1)),("Victoire réelle J2",lambda:test_clients(port,2)),("Protocole, invalides, fragmentation",lambda:test_protocole(port)),("Déconnexions et reconnexion",lambda:test_depart(port)),("Messages et victoire invalides",lambda:test_invalide(port)),("Abandon client C",lambda:test_q(port))]
            for nom,test in tests:
                test(); print("[OK] V2 :",nom,flush=True)
            print("BILAN V2 : 6/6 scénarios réussis")
        finally:
            proc.terminate(); proc.wait(timeout=5)
if __name__=="__main__":
    main()
