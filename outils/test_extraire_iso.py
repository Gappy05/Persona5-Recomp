#!/usr/bin/env python3
"""Tests de extraire_iso.py sur un petit ISO synthétique (aucun fichier du jeu)."""
import os
import struct
import sys
import tempfile
import unittest

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import extraire_iso as x

S = x.SECTEUR


def entree(nom, secteur, taille, indicateurs=0):
    n = 33 + len(nom) + (len(nom) + 1) % 2
    e = bytearray(n)
    e[0] = n
    struct.pack_into("<I", e, 2, secteur)
    struct.pack_into("<I", e, 10, taille)
    e[25] = indicateurs
    e[32] = len(nom)
    e[33:33 + len(nom)] = nom
    return bytes(e)


def image(identifiant=b"BLES-02247", eboot=b"SCE\0suite", nom=b"GROS.CPK;1"):
    d = bytearray(40 * S)
    d[S:S + 12] = b"PlayStation3"
    d[S + 16:S + 48] = identifiant.ljust(32)
    d[16 * S:16 * S + 6] = b"\1CD001"
    struct.pack_into("<I", d, 16 * S + 158, 20)
    struct.pack_into("<I", d, 16 * S + 166, S)
    racine = entree(b"\0", 20, S, 2) + entree(b"\1", 20, S, 2) + entree(b"USRDIR", 21, 2 * S, 2) \
        + entree(b"PS3UPDAT.PUP;1", 30, 4)
    d[20 * S:20 * S + len(racine)] = racine
    # le second segment est décrit dans le secteur suivant du dossier
    a = entree(b"EBOOT.BIN;1", 24, len(eboot)) + entree(nom, 25, S, 0x80)
    b = entree(nom, 28, 5)
    d[21 * S:21 * S + len(a)] = a
    d[22 * S:22 * S + len(b)] = b
    d[24 * S:24 * S + len(eboot)] = eboot
    d[25 * S:26 * S] = b"A" * S
    d[28 * S:28 * S + 5] = b"BBBBB"
    return bytes(d)


class Extraction(unittest.TestCase):
    def lancer(self, donnees):
        t = tempfile.TemporaryDirectory()
        self.addCleanup(t.cleanup)
        iso, sortie = os.path.join(t.name, "jeu.iso"), os.path.join(t.name, "sortie")
        with open(iso, "wb") as f:
            f.write(donnees)
        x.extraire(iso, sortie)
        return sortie

    def test_segments_recolles(self):
        sortie = self.lancer(image())
        with open(os.path.join(sortie, "USRDIR", "GROS.CPK"), "rb") as f:
            self.assertEqual(f.read(), b"A" * S + b"BBBBB")
        self.assertEqual(sorted(os.listdir(sortie)), ["USRDIR"])
        self.assertEqual(sorted(os.listdir(os.path.join(sortie, "USRDIR"))), ["EBOOT.BIN", "GROS.CPK"])

    def test_iso_chiffre(self):
        with self.assertRaisesRegex(x.ErreurIso, "chiffré"):
            self.lancer(image(eboot=b"\x8a\x11\x02\x99"))

    def test_autre_jeu(self):
        with self.assertRaisesRegex(x.ErreurIso, "BLUS-31604"):
            self.lancer(image(identifiant=b"BLUS-31604"))

    def test_iso_tronque(self):
        with self.assertRaisesRegex(x.ErreurIso, "incomplet"):
            self.lancer(image()[:28 * S])

    def test_nom_dangereux(self):
        with self.assertRaisesRegex(x.ErreurIso, "refusé"):
            self.lancer(image(nom=b"..\\X;1"))


if __name__ == "__main__":
    unittest.main()
