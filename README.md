# Persona 5 Recomp

Recompilation statique de *Persona 5* (PS3, BLES02247) en programme Windows natif,
avec [ps3recomp-ce](https://github.com/dysasm/ps3recomp-ce).

**Aucun fichier du jeu n'est dans ce dépôt**, ni le code généré à partir de l'EBOOT.
Il faut son propre disque pour les régénérer.

## Documentation

- [Avancement et reste à faire](docs/AVANCEMENT.md)
- [Reconstruire le projet](docs/RECONSTRUIRE.md)
- [Déboguer, outils et pièges connus](docs/DEBOGUER.md)

## Contenu

- `port/` : le projet du jeu (démarrage, fonctions système manquantes, overlay FPS, rapport de plantage, relecture de jobs SPU)
- `port/lift_jobs.py` : recompile les 35 programmes SPU bruts de l'EBOOT
- `patches/ps3recomp-ce.patch` : corrections du toolkit, à appliquer sur le commit indiqué ci-dessous
- `outils/` : compilation croisée Linux vers Windows et empaquetage (les chemins sont à adapter)
- `lanceur/` : le `.bat` de lancement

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
