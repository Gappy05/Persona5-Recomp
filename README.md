# Persona 5 Recomp

Recompilation statique de *Persona 5* (PS3, BLES02247) en programme Windows natif,
avec [ps3recomp-ce](https://github.com/dysasm/ps3recomp-ce).

**Aucun fichier du jeu n'est dans ce dépôt**, ni le code généré à partir de l'EBOOT.
Il faut son propre disque pour les régénérer.

## État

| Élément | État |
|---|---|
| Démarrage, installation des données, écran Thieves Guild | OK |
| Logos, vidéo d'intro, son | OK |
| Écran-titre 3D | s'affiche, couleurs corrigées |
| 60 FPS à l'écran-titre | en cours |
| Nouvelle partie | pas encore testé |
| Manette PS4 (SDL3) | intégrée, pas encore testée |

## Contenu

- `port/` : le projet du jeu (démarrage, fonctions système manquantes, overlay FPS, rapport de plantage, relecture de jobs SPU)
- `port/lift_jobs.py` : recompile les 35 programmes SPU bruts de l'EBOOT
- `patches/ps3recomp-ce.patch` : corrections du toolkit, à appliquer sur le commit indiqué ci-dessous
- `outils/` : compilation croisée Linux vers Windows et empaquetage (les chemins sont à adapter)
- `lanceur/` : le `.bat` de lancement

## Reconstruire

1. Extraire son disque et déchiffrer `EBOOT.BIN` en `EBOOT.elf`.
2. Cloner `ps3recomp-ce` au commit `59e4dda88f0c79de2f0751a8bd1991382cef9bbd`, puis
   `git apply patches/ps3recomp-ce.patch`.
3. Analyser et recompiler le code principal avec `tools/ppu_loader.py`, puis `tools/ppu_lifter.py`,
   dans `port/recompiled/`.
4. Recompiler les jobs SPU :
   `python3 port/lift_jobs.py EBOOT.elf <ps3recomp-ce>/tools port/jobs --regcache`
5. Compiler avec clang et CMake (`outils/mingw.cmake` pour une compilation depuis Linux).

## Corrections principales du toolkit

- **Brouillard RSX** : `fog.y` est maintenant le facteur de brouillard (modes linéaire, exp, exp2) et non plus la distance. Sans ça, l'écran-titre était entièrement blanc.
- **Jobs SPURS JobQueue** : `dmaTag` de 0 à 2, chargement en 0x1000, pointeur d'interface du CRT, jobs recompilés retrouvés par leur adresse.
- **MinGW** : variables locales aux threads, relocalisation (ASLR), en-têtes D3D12.
- **Manettes** : SDL3 lié statiquement.

Touche **F3** : afficher ou masquer l'overlay.

## Crédits

- [Gappy05](https://github.com/Gappy05) : porteur du projet
- Claude (Anthropic) : code et corrections
- [ps3recomp-ce](https://github.com/dysasm/ps3recomp-ce) : toolkit de recompilation
