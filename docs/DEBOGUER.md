# Déboguer

## Variables utiles (à mettre dans le `.bat`)

| Variable | Effet |
|---|---|
| `P5_FPS=30`, `60` ou `0` | cadence du jeu. `30` par défaut, `60` expérimental, `0` sans limite : le jeu accélère avec les FPS, à réserver aux mesures de performance |
| `REGLAGES.txt` | les réglages du joueur, lus par `LANCER.bat`. Ils passent **avant** une variable définie dans le terminal : pour un test, modifiez ou retirez le fichier |
| `P5_AUTOBOOT=0` | désactive le démarrage direct au menu |
| `P5_OVERLAY=0` | démarre sans l'overlay (F3 le remet) |
| `P5_MENU_KEYS="60:F 62:d 64:r"` | touches du menu F1 (`port/menu.cpp`), en secondes depuis la première image : `F` ouvre ou ferme, `u d l r` directions, `o` valider, `b` retour |
| `PAD_GENERIC=0` | n'essaie pas de disposition courante sur une manette inconnue |
| `P5_PROF=<fichier>` | profil de tous les fils, 8 s après l'arrivée au menu |
| `P5_CRASH_FILE=<fichier>` | adresse et pile en cas de plantage |
| `PAD_FILE=<fichier>` | appuie sur la touche écrite dans le fichier (`0x4000` = croix, `0x0008` = Start, `0x0040` = bas) |
| `SPURS_JQ_LANES=<n>` | nombre de fils SPU (0 = tout sur le fil du jeu) |
| `SPURS_JQ_INTERP=1` | jobs interprétés au lieu de recompilés, pour comparer |
| `SPURS_JQ_FRAMEDUMP=<fichier>` | enregistre la mémoire et tous les jobs de quelques images |
| `RSX_CAPTURE=<fichier>` et `RSX_CAPTURE_TRIGGER=<fichier>` | enregistre les commandes GPU quand le fichier déclencheur apparaît |

## Rejouer sans le jeu

- **Image** : `outils/build_rsx_replay.sh` compile `rsx_replay.exe`, qui rejoue une capture (`.rsxcap`) sous
  Wine avec lavapipe. Options pratiques : `--out`, `--surf`, `RSX_FP_DUMP_DIR`, `RSX_FPCONST_AT_FP`.
- **Jobs SPU** : `P5_RIG=x RIG_FRAME=<frame.gz> RIG_LOOPS=5` rejoue une image complète (864 jobs) et affiche
  le temps et une empreinte de la mémoire. **L'empreinte doit rester la même** après une optimisation.

Les captures contiennent des données du jeu : ne pas les publier.

## Pièges déjà rencontrés

| Symptôme | Cause |
|---|---|
| Plantage immédiat sous Windows, pas sous Wine | l'ASLR déplace des accès TLS mal relogés par GNU ld : désactivé dans `CMakeLists.txt` |
| Le jeu se fige, tous les fils partagent une variable | clang et MinGW ignorent `__declspec(thread)` : utiliser `__thread` |
| Job SPU arrêté avec `0x80410A11` | le CRT du job veut un pointeur d'interface non nul, et lit le noyau SPURS en dessous de 0x300 : charger le job en 0x1000 |
| Assertion dans Edge Geometry | `dmaTag` sert d'index dans une table de 3 entrées : fournir 0 à 2 |
| Écran-titre tout blanc | `fog.y` doit être le facteur de brouillard, pas la distance |
| 8 FPS alors que les fils SPU dorment | le drapeau `isSync` d'un push ne crée **pas** d'ordre entre les jobs ; seul `PushSync(tagMask)` le fait |
| Jobs lents malgré `--regcache` | les 128 registres étaient sauvés et rechargés à chaque étiquette pour tester une interruption |
| Le jeu va trop vite au-delà de 30 FPS | le moteur avance d'un pas par image. L'attente GPU de la PS3 (label `0x5A0`, `GCM_SEMA_ACQUIRE`) fait tomber à 20 FPS dès qu'une image dépasse un peu : la cadence est donc tenue à l'horloge. Voir `port/cadence.cpp` |
| Bruit noir sur les portraits à partir de `RSX_SCALE=1.5` | un portrait est fait de deux textures superposées, dont une pleine de trous noirs que le filtre étale : `port/portraits.cpp` les fusionne avant l'envoi. `P5_PORTRAITS=0` pour comparer |

## Mesurer et comparer en jeu

- `P5_PROF=<fichier>` : **F4** échantillonne tous les fils pendant 6 s
- **F6 / F7** : un fil de jobs en moins / en plus (`SPURS_JQ_LANES_MAX=9` pour dépasser le nombre de départ)
- **F8** : cache de sommets coupé / remis
- `P5_AUTOLOAD=1` : charge la première sauvegarde et passe les cinématiques tout seul (délais réglés pour `P5_FPS=0`)
- `P5_ROUTE=w20,U8,z,F4` : ensuite, joue ce parcours sans personne au clavier (`U D L R` + secondes : marcher,
  `z` croix, `s` START, `w` attendre, `F4 F5 F9 F11` : ces touches, `z*5` : cinq fois)
- **F9** : nombre de fils de conversion des sommets, de 0 à 3 (`RSX_VFETCH_THREAD`)
- **F5** : capture des jobs d'une image (`SPURS_JQ_FRAMEDUMP=<fichier>`), à rejouer avec `P5_RIG` et `RIG_FRAME`
- `RSX_HITCH_LOG=50` : écrit dans le journal chaque image de plus de 50 ms, avec le nombre de shaders compilés
- `RSX_ASYNC_RESERVE=0` : revient à la préparation des shaders un par un, pour comparer. Donner un dossier vide à
  `PS3RECOMP_DXBC_CACHE`, sinon tout est déjà compilé
- `SPURS_JOB_CONSTCHECK=1` : vérifie après chaque job que les masques que `lift_jobs.py` a figés n'ont pas changé
- **F11** : enregistre une seconde de chronologie avec `PS3_FTRACE=1000000:1:<fichier>` (chaque job y figure)
- `PS3_FTRACE=88:1:<fichier>` puis `tools/ftrace_report.py` du toolkit : qui attend qui, image par image
- `RSX_CAPTURE_FRAMES=3` avec F5 : capture de trois images RSX, à rejouer avec `rsx_replay --bench 80 --fifo`
  et `RSX_NULL_GPU=1` pour mesurer le fil RSX sans la carte graphique
- `RSX_TEX_WATCH_CHECK=1` : relit les textures dites inchangées et signale une écriture manquée
