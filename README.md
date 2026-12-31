# Persona 5 Recomp

Recompilation statique de *Persona 5* (PS3, BLES02247) en programme Windows natif,
avec [ps3recomp-ce](https://github.com/dysasm/ps3recomp-ce).

**Aucun fichier du jeu n'est dans ce dépôt**, ni le code généré à partir de l'EBOOT.
Il faut son propre disque pour les régénérer.

## Démarrage rapide (Windows 10/11, 64 bits)

Il faut [Git](https://git-scm.com/download/win), [Python 3.10 ou plus récent](https://www.python.org/downloads/),
environ 40 Go libres et l'ISO **déchiffrée** de votre disque. Le processeur doit gérer AVX2 et FMA.
Dans PowerShell :

```powershell
git clone https://github.com/Gappy05/Persona5-Recomp
cd Persona5-Recomp
powershell -ExecutionPolicy Bypass -File installer.ps1 -Iso "D:\Persona 5.iso"
```

Le script télécharge ses outils (empreintes vérifiées), extrait le disque, recompile le jeu et prépare
`travail\jeu\`. Rien n'est installé dans Windows. S'il est interrompu, relancez la même commande.
Lancez ensuite `travail\jeu\LANCER.bat`.

| Disque | Identifiant | État |
|---|---|---|
| Persona 5, Europe (PS3) | `BLES02247` | seul pris en charge |

## En cas de problème

- **« ISO chiffrée »** : l'ISO doit être déchiffrée avec la clé de votre disque avant d'être donnée au script.
- **Échec d'une étape** : relancez la commande ; les étapes terminées ne sont pas refaites.
- **Plantage en jeu** : joignez `logs\run1.log` et `logs\crash1.txt` à une
  [issue](https://github.com/Gappy05/Persona5-Recomp/issues). N'envoyez jamais de fichier du jeu.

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

## Licence

Le code de ce dépôt est sous [licence MIT](LICENSE). Elle ne couvre pas le jeu : Persona 5 appartient à ATLUS et SEGA.

`patches/ps3recomp-ce.patch` modifie ps3recomp-ce, aussi sous licence MIT :
Copyright (c) 2026 Ned Heller / sp00nznet and the ps3recomp-ce Contributors.

## Crédits

- [Gappy05](https://github.com/Gappy05) : porteur du projet
- Claude (Anthropic) : code et corrections
- [ps3recomp-ce](https://github.com/dysasm/ps3recomp-ce) : toolkit de recompilation
