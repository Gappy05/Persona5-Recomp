#!/usr/bin/env python3
"""Extrait un ISO déchiffré de Persona 5 (PS3, BLES02247).

usage : extraire_iso.py <jeu.iso> <dossier de sortie>

Les CPK du disque dépassent la taille d'un segment ISO9660 et y sont découpés en
plusieurs entrées du même nom, recollées ici. La mise à jour du firmware
(PS3UPDAT.PUP) n'est pas extraite. Un fichier déjà présent à la bonne taille est gardé.
"""
import os
import struct
import sys

SECTEUR = 2048
BLOC = 16 << 20
IDENTIFIANT = "BLES-02247"


class ErreurIso(Exception):
    pass


def lire(f, secteur, taille):
    f.seek(secteur * SECTEUR)
    donnees = f.read(taille)
    if len(donnees) != taille:
        raise ErreurIso("ISO incomplet")
    return donnees


def entrees(f, secteur, taille):
    """(nom, secteur, taille, indicateurs) de chaque entrée d'un dossier."""
    d = lire(f, secteur, taille)
    i = 0
    while i < taille:
        n = d[i]
        if not n:                       # une entrée ne chevauche jamais deux secteurs
            i = (i // SECTEUR + 1) * SECTEUR
            continue
        nom = d[i + 33:i + 33 + d[i + 32]]
        if nom not in (b"\0", b"\1"):   # . et ..
            nom = nom.decode("ascii").split(";")[0]
            if nom in ("", ".", "..") or set(nom) & set('/\\:'):
                raise ErreurIso("nom de fichier refusé : %r" % nom)
            yield (nom, struct.unpack_from("<I", d, i + 2)[0],
                   struct.unpack_from("<I", d, i + 10)[0], d[i + 25])
        i += n


def fichiers(f, secteur, taille, chemin=()):
    """(chemin, [(secteur, taille), ...]) de chaque fichier, segments regroupés."""
    segments = []
    for nom, s, t, indicateurs in entrees(f, secteur, taille):
        if indicateurs & 0x02:
            yield from fichiers(f, s, t, chemin + (nom,))
            continue
        segments.append((s, t))
        if not indicateurs & 0x80:      # 0x80 : un autre segment suit
            yield chemin + (nom,), segments
            segments = []


def verifier(f):
    """Racine (secteur, taille) du disque, après contrôle du jeu et du déchiffrement."""
    if lire(f, 1, 12) != b"PlayStation3":
        raise ErreurIso("ce n'est pas un disque PS3")
    identifiant = lire(f, 1, 48)[16:].split(b"\0")[0].decode("ascii", "replace").strip()
    if identifiant != IDENTIFIANT:
        raise ErreurIso("disque %s : seul %s est pris en charge" % (identifiant, IDENTIFIANT))
    d = lire(f, 16, SECTEUR)
    if d[1:6] != b"CD001":
        raise ErreurIso("système de fichiers ISO9660 introuvable")
    racine = struct.unpack_from("<I", d, 158)[0], struct.unpack_from("<I", d, 166)[0]
    for chemin, segments in fichiers(f, *racine):
        if chemin[-1] == "EBOOT.BIN":
            if lire(f, segments[0][0], 4) != b"SCE\0":
                raise ErreurIso("ISO encore chiffré : il faut un ISO déchiffré avec la clé de son disque")
            return racine
    raise ErreurIso("EBOOT.BIN introuvable")


def extraire(iso, sortie):
    with open(iso, "rb") as f:
        for chemin, segments in fichiers(f, *verifier(f)):
            if chemin[-1] == "PS3UPDAT.PUP":
                continue
            cible = os.path.join(sortie, *chemin)
            total = sum(t for _, t in segments)
            if os.path.exists(cible) and os.path.getsize(cible) == total:
                continue
            os.makedirs(os.path.dirname(cible), exist_ok=True)
            print("  %s (%.1f Mo)" % ("/".join(chemin), total / 1e6), flush=True)
            with open(cible + ".partiel", "wb") as o:
                for secteur, reste in segments:
                    f.seek(secteur * SECTEUR)
                    while reste:
                        bloc = f.read(min(reste, BLOC))
                        if not bloc:
                            raise ErreurIso("ISO incomplet")
                        o.write(bloc)
                        reste -= len(bloc)
            os.replace(cible + ".partiel", cible)


if __name__ == "__main__":
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    try:
        extraire(sys.argv[1], sys.argv[2])
    except (ErreurIso, OSError) as e:
        sys.exit("ERREUR : %s" % e)
