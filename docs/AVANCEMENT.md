# Avancement

Machine de test : Ryzen 5 5500, RX 7600, 16 Go, Windows 11.

## Fait

- Démarrage, installation des données, écran Thieves Guild, logos, intro et son
- Écran-titre et menu principal (New Game, Load Game, Config) avec les bonnes couleurs
- Clavier : flèches, Z = croix, X = rond, A = carré, S = triangle, Entrée = Start
- 35 jobs SPU recompilés en natif, exécutés sur plusieurs fils
- Démarrage direct au menu, cache de shaders préparé au lancement

## Performance au menu

| Version | FPS | Changement |
|---|---|---|
| v9 | 1 | jobs interprétés |
| v10 | 9 | jobs recompilés |
| v13 | 8 | plusieurs fils, mais bloqués par un ordre inutile |
| v15 | 52–55 | ordre des jobs corrigé, sauvegarde inutile des registres supprimée |
| v16 | 57–59 | runtime en AVX2, moins de réveils de fils, `PS3RECOMP_REMAP_FLAT=1`, `RSX_ENCODE_THREAD=1` |
| v17 | pas encore mesurée sur PC | jobs sans test d'interruption, sommets lus par plage entière et en AVX2, un START à l'écran-titre |

Les autres écrans tournent à 128 FPS.

## En cours

- 60 FPS au menu : v16 est à 57–59, il reste quelques images par seconde à gagner (jobs SPU et lecture des sommets)

## Reste à faire

- Lancer une nouvelle partie et corriger ce qui apparaît
- Tester une manette PS4 en jeu (SDL3 est intégré)
- Fonctions système sans implémentation : `cellSail`, polices, clavier japonais (`cellImeJp`), en ligne
- Traduction française (fichier `mod.cpk`) une fois le jeu jouable
