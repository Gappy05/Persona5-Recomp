# Avancement

Machine de test : Ryzen 5 5500, RX 7600, 16 Go, Windows 11.

## Fait

- Démarrage, installation des données, écran Thieves Guild, logos, intro et son
- Écran-titre et menu principal (New Game, Load Game, Config) avec les bonnes couleurs
- Clavier : flèches, Z = croix, X = rond, A = carré, S = triangle, Entrée = Start
- 35 jobs SPU recompilés en natif, exécutés sur plusieurs fils
- Début du jeu jouable jusqu'à Yongen-Jaya, manette PS4 et clavier
- Démarrage direct au menu, cache de shaders préparé au lancement

## Performance au menu

| Version | FPS | Changement |
|---|---|---|
| v9 | 1 | jobs interprétés |
| v10 | 9 | jobs recompilés |
| v13 | 8 | plusieurs fils, mais bloqués par un ordre inutile |
| v15 | 52–55 | ordre des jobs corrigé, sauvegarde inutile des registres supprimée |
| v16 | 57–59 | runtime en AVX2, moins de réveils de fils, `PS3RECOMP_REMAP_FLAT=1`, `RSX_ENCODE_THREAD=1` |
| v17 | 64–68 | jobs sans test d'interruption, sommets lus par plage entière et en AVX2, un START à l'écran-titre |
| v21 | 90–92 | permutations SPU en vectoriel, 6 fils de jobs, cache de sommets coupé, indices décodés en AVX2 |

Les autres écrans tournent à 128 FPS.

## Performance en ville (Yongen-Jaya)

Moyennes sur 5 s, même parcours.

| Version | Quai du métro | Ruelles |
|---|---|---|
| v17 | 38–49 | pas mesuré |
| v21 | 51–61 | 50–70 |
| v24 | 60–74 | 44–61 au plus chargé, 80 au calme |
| v31 | 68–89 | 54–56 au plus chargé, 67–89 ailleurs, 120 dans les coins vides |

Le quai est au plus bas quand la foule sort du train. Le premier passage devant un nouveau décor peut encore
bloquer 0,1 à 0,6 s : le shader est compilé, puis gardé dans `shaders`.

## En cours

- Derniers passages sous 60 FPS dans les ruelles : le fil principal du jeu attend ses ouvriers `gfdJobQueueFiberWorker`
  4 à 7 ms par image (`PS3_FTRACE`). Point le plus lourd : devant l'Old Apartment (3 000 jobs par image).
  Le fil RSX (13 ms) et un job d'animation `00C7E780` (1 à 1,4 ms, seul sur le chemin critique) y limitent tout

## Reste à faire

- Avancer plus loin dans l'histoire et corriger ce qui apparaît
- Fonctions système sans implémentation : `cellSail`, polices, clavier japonais (`cellImeJp`), en ligne
- Traduction française (fichier `mod.cpk`) une fois le jeu jouable
