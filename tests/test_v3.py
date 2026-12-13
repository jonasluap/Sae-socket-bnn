#!/usr/bin/env python3
"""Tests réseau du serveur V3 avec des clients TCP de simulation."""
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


def spectator(port, pile, history=(), tour=1):
    sp = Peer(port, pile)
    sp.expect("start 3")
    for event in history:
        sp.expect(event)
    sp.expect(f"tour {tour}")
    return sp


def shot(players_, specs, joueur, coord, result, tour_suivant, fragment=False):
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
    for sp in specs:
        sp.expect(f"tir {joueur} {coord} {result}")
        sp.expect(f"tour {tour_suivant}")


def test_observation(port):
    with contextlib.ExitStack() as pile:
        j1, j2 = players(port, pile)
        s1 = spectator(port, pile)
        s2 = spectator(port, pile)
        j1.send("K1")
        j1.expect("erreur")
        s1.silent()
        shot((j1, j2), (s1, s2), 1, "B7", "touche", 2, fragment=True)
        s3 = spectator(port, pile, ["tir 1 B7 touche"], 2)
        s1.send("q")
        s1.closed()
        s2.send("A9")  # Un spectateur ne peut pas jouer
        s2.closed()
        # La partie continue même si deux spectateurs sont partis
        shot((j1, j2), (s3,), 2, "B7", "eau", 1)
        j1.send("B7")
        j1.expect("erreur")
        s3.silent()
        # Connexion pendant l'attente du résultat du tir
        j1.send("C5")
        j2.expect("continue C5")
        s4 = spectator(port, pile, ["tir 1 B7 touche", "tir 2 B7 eau"], 1)
        j2.send("eau")
        j1.expect("eau")
        for sp in (s3, s4):
            sp.expect("tir 1 C5 eau")
            sp.expect("tour 2")
        j2.send("q")
        j1.expect("abandon")
        for sp in (s3, s4):
            sp.expect("abandon")
            sp.closed()
        j1.closed()
        j2.closed()


def test_victoire(port, gagnant):
    with contextlib.ExitStack() as pile:
        j = players(port, pile)
        sp = spectator(port, pile)
        touches = [0, 0]
        tirs = [0, 0]
        joueur = 1
        while True:
            i = joueur - 1
            coord = CASES[tirs[i]]
            tirs[i] += 1
            result = "touche" if joueur == gagnant else "eau"
            touches[i] += result == "touche"
            fin = touches[i] == 17
            shot(j, (sp,), joueur, coord, result, 0 if fin else 3 - joueur)
            if fin:
                j[2 - joueur].send(f"{joueur}wins")
                j[i].expect(f"{joueur}wins")
                sp.expect(f"{joueur}wins")
                sp.closed()
                for p in j:
                    p.closed()
                break
            joueur = 3 - joueur


def test_depart(port):
    with contextlib.ExitStack() as pile:
        # Un premier joueur peut partir avant que son adversaire arrive
        premier = Peer(port, pile)
        premier.expect("attente")
        premier.sock.close()
        j1, j2 = players(port, pile)
        sp = spectator(port, pile)
        sp.sock.close()
        autre = spectator(port, pile)
        # J2 part alors que l'arbitre attend J1
        j2.sock.close()
        j1.expect("abandon")
        autre.expect("abandon")
        autre.closed()
        j1.closed()


def test_capacite(port):
    with contextlib.ExitStack() as pile:
        j1, j2 = players(port, pile)
        specs = [spectator(port, pile) for _ in range(32)]
        refuse = Peer(port, pile)
        refuse.expect("complet")
        refuse.closed()
        specs[0].send("q")
        specs[0].closed()
        specs[0] = spectator(port, pile)
        shot((j1, j2), specs, 1, "A1", "eau", 2)
        j2.send("q")
        j1.expect("abandon")
        for sp in specs:
            sp.expect("abandon")
            sp.closed()
        j1.closed()
        j2.closed()



class ClientC:
    """Véritable client V3, piloté via son entrée et son journal."""
    def __init__(self, port, pile):
        self.log = pile.enter_context(tempfile.TemporaryFile())
        self.proc = subprocess.Popen(
            [str(ROOT / "client_v3"), "127.0.0.1", str(port)],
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


def test_clients_c(port, gagnant):
    # Deux vrais joueurs et deux vrais spectateurs, dont un arrivé après le premier tir
    with contextlib.ExitStack() as pile:
        j1 = ClientC(port, pile)
        j1.wait_text("En attente d'un adversaire")
        j2 = ClientC(port, pile)
        j1.wait_text("vous êtes le joueur 1")
        j2.wait_text("vous êtes le joueur 2")
        joueurs = [j1, j2]
        flottes = [j1.flotte(), j2.flotte()]

        sp = ClientC(port, pile)
        sp.wait_text("Vous êtes spectateur (rôle 3)")
        sp.wait_text("Tour du joueur 1")
        specs = [sp]
        plans = [
            iter(flottes[1] if gagnant == 1 else [c for c in CASES if c not in flottes[1]]),
            iter(flottes[0] if gagnant == 2 else [c for c in CASES if c not in flottes[0]]),
        ]
        for tour in range(1, 18):
            for i, client in enumerate(joueurs):
                client.wait_text("Votre tir (ex : B7, q pour quitter) : ")
                coord = next(plans[i])
                resultat = "touché !" if i + 1 == gagnant else "à l'eau."
                client.send(coord)
                client.wait_text(f"Votre tir en {coord} : {resultat}")
                event = f"Joueur {i + 1} tire en {coord} : {resultat}"
                for observateur in specs:
                    observateur.wait_text(event)
                if tour == 1 and i == 0:
                    retard = ClientC(port, pile)
                    retard.wait_text("Vous êtes spectateur (rôle 3)")
                    retard.wait_text(event)
                    retard.wait_text("État initial reçu.")
                    retard.wait_text("Tour du joueur 2")
                    specs.append(retard)
                if tour == 17 and i + 1 == gagnant:
                    client.wait_text(f"Vous avez gagné ! ({gagnant}wins)")
                    perdant = joueurs[1 - i]
                    perdant.wait_text("Cases de bateau restantes : 0 / 17")
                    perdant.wait_text(f"Votre flotte est coulée, l'adversaire a gagné. ({gagnant}wins)")
                    for observateur in specs:
                        observateur.wait_text(f"Le joueur {gagnant} a gagné ! ({gagnant}wins)")
                        observateur.wait_text(f"Joueur {gagnant} : 17 / 17 touches")
                        journal = observateur.journal()
                        assert "Votre tir (ex" not in journal, "Un spectateur ne doit pas jouer"
                        assert "Mes bateaux" not in journal, "Un spectateur ne doit pas placer de flotte"
                    for p in joueurs + specs:
                        assert p.proc.wait(timeout=5) == 0, "Code de sortie client non nul"
                    return
        raise AssertionError("Partie non terminée")


def test_abandon_client_c(port):
    # L'observateur C doit se terminer normalement quand un joueur quitte
    with contextlib.ExitStack() as pile:
        j1, j2 = players(port, pile)
        sp = ClientC(port, pile)
        sp.wait_text("Tour du joueur 1")
        j1.send("q")
        j2.expect("abandon")
        sp.wait_text("Partie interrompue (abandon d'un joueur).")
        assert sp.proc.wait(timeout=5) == 0, "Code de sortie spectateur non nul"


def main():
    subprocess.run(["make", "serveur_v3", "client_v3"], cwd=ROOT, check=True)
    with tempfile.TemporaryDirectory() as tmp:
        chemin_log = Path(tmp) / "serveur.log"
        with chemin_log.open("wb") as sortie:
            proc = subprocess.Popen([str(ROOT / "serveur_v3"), "0"], cwd=ROOT,
                                    stdout=sortie, stderr=subprocess.STDOUT)
        try:
            # Port réservé directement par le serveur, sans course entre bind
            port = None
            deadline = time.monotonic() + 5
            while time.monotonic() < deadline:
                if proc.poll() is not None:
                    raise RuntimeError("Le serveur s'est arrêté au démarrage")
                data = chemin_log.read_text(encoding="utf-8", errors="replace")
                match = re.search(r"en écoute sur le port (\d+)", data)
                if match:
                    port = int(match.group(1))
                    break
                time.sleep(0.03)
            if not port:
                raise RuntimeError("Port d'écoute non trouvé")
            print(f"Serveur de test V3 : port {port}", flush=True)
            scenarios = [
                ("Spectateurs multiples, retardataires, tir fragmenté, invalides, départ", test_observation),
                ("Victoire J1 et annonce aux spectateurs", lambda p: test_victoire(p, 1)),
                ("Victoire J2 et annonce aux spectateurs", lambda p: test_victoire(p, 2)),
                ("Déconnexions et nouvelle partie", test_depart),
                ("32 spectateurs, refus du 33e et réutilisation d'une place", test_capacite),
                ("Vrais clients C : victoire J1 et deux spectateurs", lambda p: test_clients_c(p, 1)),
                ("Vrais clients C : victoire J2 et deux spectateurs", lambda p: test_clients_c(p, 2)),
                ("Vrai spectateur C : abandon", test_abandon_client_c),
            ]
            for nom, scenario in scenarios:
                scenario(port)
                print(f"[OK] {nom}", flush=True)
            print(f"BILAN V3 : {len(scenarios)}/{len(scenarios)} scénarios réussis")
        except Exception:
            print("--- Journal du serveur ---")
            print(chemin_log.read_text(encoding="utf-8", errors="replace"))
            raise
        finally:
            proc.terminate()
            try:
                proc.wait(timeout=3)
            except subprocess.TimeoutExpired:
                proc.kill()
                proc.wait()


if __name__ == "__main__":
    main()
