#!/usr/bin/env python3
"""Affiche l'adresse de fin de la dernière section exécutable d'un ELF PS3 (--code-end de ppu_lifter.py)."""
import struct
import sys

SHF_EXECINSTR = 4

d = open(sys.argv[1], "rb").read()
if d[:6] != b"\x7fELF\x02\x02":
    sys.exit("ERREUR : ELF 64 bits gros-boutiste attendu")
debut, = struct.unpack_from(">Q", d, 0x28)
nombre, = struct.unpack_from(">H", d, 0x3C)
fins = []
for i in range(nombre):
    _, _, indicateurs, adresse, _, taille = struct.unpack_from(">IIQQQQ", d, debut + i * 64)
    if indicateurs & SHF_EXECINSTR:
        fins.append(adresse + taille)
if not fins:
    sys.exit("ERREUR : aucune section exécutable")
print(hex(max(fins)))
