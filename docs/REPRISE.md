# Reprendre le projet de A à Z

Tout ce qu'il faut pour continuer seul, à part votre disque. À lire aussi : [Reconstruire](RECONSTRUIRE.md),
[Déboguer](DEBOGUER.md), [Avancement](AVANCEMENT.md).

## Comment ça marche

1. `outils/extraire_iso.py` sort les fichiers du disque, RPCS3 déchiffre `EBOOT.BIN` en `EBOOT.elf`.
2. `ppu_lifter.py` (toolkit) traduit le code PPU en C++ : 36 093 fonctions. `port/lift_jobs.py` traduit les 35 jobs SPU.
3. Clang compile ce code avec le toolkit `ps3recomp-ce` et le contenu de `port/`.
4. `LANCER.bat` règle les variables et lance l'exe.

| Où | Quoi |
|---|---|
| `port/main.cpp` | démarrage, horloge du vblank, touches |
| `port/cadence.cpp`, `port/scripts60.cpp` | 30 ou 60 FPS |
| `port/portraits.cpp` | portraits des dialogues nets au-dessus de 720p |
| `port/overlay.cpp`, `port/autoboot.c` | compteur de FPS, arrivée directe au menu |
| `patches/ps3recomp-ce.patch` | toutes nos corrections du toolkit, sur le commit `59e4dda88` |
| `lanceur/` | `LANCER.bat`, `REGLAGES.txt`, et le lanceur (`src/lanceur.c`) |
| `installer.ps1` | de l'ISO au jeu, sous Windows |
| `recomplauncher.json` | installation et réglages dans RecompLauncher |

Rien d'utile n'est resté hors du dépôt. Ce qui n'y est pas se refait depuis le disque.

## Modifier le toolkit

```bash
git clone https://github.com/dysasm/ps3recomp-ce && cd ps3recomp-ce
git checkout 59e4dda88f0c79de2f0751a8bd1991382cef9bbd
git apply ../Persona5-Recomp/patches/ps3recomp-ce.patch && git add -A
# ... modifier, puis :
git add -A && git diff --cached --binary 59e4dda88 > ../Persona5-Recomp/patches/ps3recomp-ce.patch
```

Deux versions du patch en conflit : ne pas fusionner le fichier à la main. Appliquer chacune sur sa copie du toolkit,
fusionner les sources, régénérer.

## Tester vite

- **Démarrage sans les données du jeu**, sous Wine, en 18 s : `EBOOT.elf` et `PARAM.SFO` suffisent. Dans le journal,
  chercher `null-write` et `[mfc] REJECTED` : il ne doit y en avoir aucun. Si Wine s'arrête sur
  `free(): invalid pointer`, le lancer avec `env -i`.
- **En jeu** : `P5_AUTOLOAD=1` et `P5_ROUTE` (voir Déboguer). Leurs délais sont réglés pour `P5_FPS=0`.
- **Jobs SPU et images** : captures rejouées sans le jeu (voir Déboguer). L'empreinte doit rester la même.

## Le mode 60 FPS

Le moteur avance d'un pas fixe par image. `P5_FPS=60` divise ces pas par deux, d'après le patch RPCS3 de TGEnigma et rexis :

- 256 constantes, changées en mémoire au démarrage (`port/fps60_data.h`) ;
- 53 instructions, traduites sous leurs deux formes et choisies à l'exécution (`port/fps60.json`) ;
- les scripts et les messages comptent une image sur deux (`port/scripts60.cpp`).

`outils/patch_60fps.py` régénère les deux tables. Si une animation va deux fois trop vite, il manque sans doute son pas :
chercher une constante proche de 0,0333 ou 0,333 près de son code. Le wiki de RPCS3 signale des blocages à 60 FPS, à
essayer en `P5_FPS=30` : une énigme du 2e palais et des ascenseurs du 5e.

## À faire, dans l'ordre

1. **Clignement des yeux dans les portraits** : avec la bêta 2, une bande noire apparaissait à gauche, en 1440p. La bêta 3
   corrige une cause reproduite sur une image de test (le filtre lisait le bord opposé de la texture), à confirmer en jeu.
   Sinon, capturer un clignement : F5 avec `RSX_CAPTURE_FRAMES=300`, puis `rsx_replay` avec `RSX_DRAW_TRACE_FRAME`.
2. Baisses de FPS des premières minutes (35 à 50) : sans doute la préparation des shaders, pas confirmé.
3. Finir le premier palais, puis avancer dans l'histoire.
4. Manettes PS4 et PS5 dans la version de l'installateur : il y manque SDL3.
5. Linux et Steam Deck, d'abord par Proton.

**Ne pas repartir de la branche `v32-a-tester`** : la v33, sans doute issue d'elle, exécutait mal un job audio et plantait au
démarrage. Ses optimisations SPU sont à revoir une par une.

## Sortir une version

1. Mettre à jour `docs/NOTES_VERSION.md`.
2. Onglet **Actions**, **Release**, **Run workflow**, avec le nom de la version, par exemple `v0.1.0-beta.2`.
3. GitHub fabrique le zip, essaie l'installateur sous Windows et publie une pre-release.

Ne jamais publier l'exe du jeu : il contient le code de Persona 5 traduit. Le zip ne contient que nos outils.

Pour RecompLauncher, `recomplauncher.json` est prêt et conforme à leur schéma, mais pas encore essayé dans leur
application. Leur guide demande aussi que le zip contienne tous ses outils : les nôtres sont encore téléchargés.
