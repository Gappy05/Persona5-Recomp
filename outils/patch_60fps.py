#!/usr/bin/env python3
"""Génère port/fps60.json (instructions, pour ppu_lifter.py --insn-patches) et port/fps60_data.h (constantes en
mémoire) à partir du patch « 60 FPS » de RPCS3 (TGEnigma, rexis), et vérifie chaque valeur d'origine dans l'EBOOT.

    python3 outils/patch_60fps.py EBOOT.elf patch.yml port/
"""
import json
import re
import struct
import sys

elf, yml, sortie = sys.argv[1:4]
d = open(elf, "rb").read()
phoff, = struct.unpack_from(">Q", d, 0x20)
segments = []
for i in range(struct.unpack_from(">H", d, 0x38)[0]):
    t, _, off, va, _, taille, _, _ = struct.unpack_from(">IIQQQQQQ", d, phoff + i * 56)
    if t == 1:
        segments.append((va, off, taille))


def mot(a):
    for va, off, taille in segments:
        if va <= a < va + taille:
            return struct.unpack_from(">I", d, off + a - va)[0]
    sys.exit(f"ERREUR : 0x{a:08X} hors de l'EBOOT")


bloc = re.search(r"^  60 FPS:.*?(?=^PPU-|\Z)", open(yml).read(), re.M | re.S).group(0)
flottants, instructions = {}, []
for genre, adresse, valeur in re.findall(r"^\s*- \[ ?(be\w+), ?(0x\w+), ?(\S+) ?\]", bloc, re.M):
    a, o = int(adresse, 16), mot(int(adresse, 16))
    if genre == "bef32":
        n, = struct.unpack(">I", struct.pack(">f", float(valeur)))
        vieux, neuf = (struct.unpack(">f", struct.pack(">I", x))[0] for x in (o, n))
        if abs(neuf * 2 - vieux) > 1e-5:
            sys.exit(f"ERREUR : 0x{a:08X} vaut {vieux}, pas le double de {neuf}")
        flottants[a] = (o, n)
        continue
    n = int(valeur, 16)
    # Interpréteurs de scripts : le patch y détourne le code, le portage le fait dans cadence.cpp.
    if a >= 0xB44E00 or 0x1F1000 <= a < 0x1F3000 or 0x575000 <= a < 0x577000:
        continue
    instructions.append({"addr": f"0x{a:08X}", "orig": f"0x{o:08X}", "new": f"0x{n:08X}", "guard": "g_p5_60"})
for a, o, fn in ((0x1F2638, 0x30840001, "p5_script_tick"), (0x575FC4, 0x3084FFFC, "p5_wait4_r4"),
                 (0x575FE0, 0x3063FFFF, "p5_wait1_r3"), (0x576020, 0x3084FFFC, "p5_wait4_r4"),
                 (0x57602C, 0x3084FFFF, "p5_wait1_r4")):
    instructions.append({"addr": f"0x{a:08X}", "orig": f"0x{o:08X}", "call": fn, "guard": "g_p5_60"})
instructions.append({"addr": "0x001F263C", "orig": "0x30A50001", "new": "0x60000000", "guard": "g_p5_60"})
for e in instructions:
    if mot(int(e["addr"], 16)) != int(e["orig"], 16):
        sys.exit(f"ERREUR : instruction inattendue en {e['addr']}")

with open(f"{sortie}/fps60.json", "w") as f:
    f.write('{"patches": [\n' + ",\n".join(json.dumps(e) for e in instructions) + "\n]}\n")
with open(f"{sortie}/fps60_data.h", "w") as f:
    f.write("/* Généré par outils/patch_60fps.py : adresse, valeur à 30 images/s, valeur à 60. */\n")
    f.write("static const struct { uint32_t addr, at30, at60; } kStep60[] = {\n")
    f.writelines(f"    {{0x{a:08X}u, 0x{o:08X}u, 0x{n:08X}u}},\n" for a, (o, n) in flottants.items())
    f.write("};\n")
print(f"{len(instructions)} instructions, {len(flottants)} constantes")
