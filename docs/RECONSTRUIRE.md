# Reconstruire le projet

Testé depuis Ubuntu (clang 18.1.3, mingw-w64 GCC 13 posix, CMake et Ninja) vers Windows 11.
Dans la suite, `$W` est le dossier de travail.

**Sous Windows, sans Linux** : `installer.ps1`, à la racine du dépôt, fait toutes les étapes ci-dessous
avec WinLibs (GCC 16.2, clang 23.1.3, en-têtes MinGW-w64 14) et `outils/mingw-natif.cmake`. Différences :

- `DirectX-Headers` n'est pas nécessaire, les en-têtes D3D12 de MinGW-w64 14 suffisent ;
- SDL3 est le paquet officiel, avec `SDL3.dll` et `gamecontrollerdb.txt` à côté de l'exe ;
- zlib n'est pas inclus : pas de captures compressées ;
- FFmpeg est chargé à l'exécution (`PS3RECOMP_FFMPEG_RUNTIME`).

## 1. Ce qu'il faut

| Élément | Où | Remarque |
|---|---|---|
| Disque Persona 5 PS3 (BLES02247) | le vôtre | `EBOOT.BIN` à déchiffrer en `EBOOT.elf` (RPCS3 : Utilities > Decrypt PS3 Binaries) |
| `ps3recomp-ce` | `github.com/dysasm/ps3recomp-ce`, commit `59e4dda88f0c79de2f0751a8bd1991382cef9bbd` | appliquer `patches/ps3recomp-ce.patch` |
| `DirectX-Headers` | `github.com/microsoft/DirectX-Headers`, commit `364a2f4` | les en-têtes D3D12 de MinGW sont trop anciens |
| SDL3 3.2.31, compilé en statique pour Windows | `github.com/libsdl-org/SDL` | manettes |
| zlib pour MinGW | paquet `libz-mingw-w64-dev` | captures d'images et de jobs |

```bash
apt install clang lld ninja-build cmake mingw-w64 libz-mingw-w64-dev python3
git clone https://github.com/dysasm/ps3recomp-ce && cd ps3recomp-ce
git checkout 59e4dda88f0c79de2f0751a8bd1991382cef9bbd
git apply <ce dépôt>/patches/ps3recomp-ce.patch
```

## 2. Recompiler le code principal (PPU)

```bash
python3 ps3recomp-ce/tools/ppu_loader.py EBOOT.elf -o out/
python3 ps3recomp-ce/tools/ppu_lifter.py EBOOT.elf \
    --functions out/EBOOT.functions.json --hle-stubs out/EBOOT.imports.json \
    --code-end $(python3 outils/fin_du_code.py EBOOT.elf) --chunks 33 \
    --insn-patches port/fps60.json --output recompiled/
```

Sans `--code-end`, des données sont prises pour du code : 1,5 Go de sources fausses. `port/fps60.json` contient les
instructions du mode 60 images par seconde, choisies à l'exécution par `P5_FPS`. Il vient, avec `port/fps60_data.h`, du
patch RPCS3 de TGEnigma et rexis, par `outils/patch_60fps.py`, qui vérifie chaque valeur d'origine dans l'EBOOT.

Résultat attendu : 33 fichiers `ppu_recomp_NNN.cpp`, 36 093 fonctions, environ 317 Mo.

## 3. Recompiler les jobs SPU

```bash
python3 port/lift_jobs.py EBOOT.elf ps3recomp-ce/tools port/jobs --regcache
```

35 programmes bruts sont trouvés dans l'EBOOT (sans en-tête ELF). Le 36e, la vidéo CRI, a un en-tête
et est pris automatiquement par CMake (`PORT_SPU_INPUTS`).

Deux réglages du convertisseur SPU, mis à `1` par défaut par `lift_jobs.py` :

| Variable | Effet |
|---|---|
| `SPU_RC_NO_REF=1` | ne garde que la version rapide de chaque fonction (un tiers de code en moins à compiler) |
| `SPU_RC_NO_IRQ=1` | retire le test d'interruption SPU à chaque étiquette. Valable seulement parce que ces 35 jobs n'activent jamais les interruptions |

Pour retrouver exactement la v16 (57–59 FPS), prendre le commit `5932794` : `SPU_RC_NO_REF=1`, sans
`SPU_RC_NO_IRQ`. Cette seconde option n'arrive qu'avec la v17.

## 4. Compiler pour Windows

```bash
H="-D_WIN32_WINNT=0x0A00 -DWINVER=0x0A00 -DNTDDI_VERSION=0x0A000006 \
 -include $W/outils/mingw_compat.h -isystem $W/DirectX-Headers/include/directx \
 -isystem $W/DirectX-Headers/include -isystem $W/outils/shim"
cmake -S port -B win -G Ninja -DCMAKE_TOOLCHAIN_FILE=$W/outils/mingw.cmake \
  -DPS3RECOMP_DIR=$W/ps3recomp-ce -DRECOMP_DIR=$W/recompiled -DPORT_SPU_INPUTS=$W/EBOOT.elf \
  -DPS3RECOMP_X86_LEVEL=x86-64-v3 \
  -DPS3RECOMP_PAD_SDL3=ON -DSDL3_DIR=$W/sdl3/lib/cmake/SDL3 \
  -DZLIB_LIBRARY_RELEASE=/usr/x86_64-w64-mingw32/lib/libz.a \
  -DCMAKE_EXE_LINKER_FLAGS=-static \
  -DCMAKE_CXX_FLAGS="$H -mllvm -enable-misched=false" \
  -DCMAKE_C_FLAGS="$H -DPS3RECOMP_PAD_SDL_STATIC -D_FILE_OFFSET_BITS=64" \
  -DCMAKE_CXX_STANDARD_LIBRARIES="-Wl,--start-group -lstdc++ -lgcc_eh -lgcc -lwinpthread -lmingwex -lmingw32 -lm -lmsvcrt -lkernel32 -luser32 -lgdi32 -lwinmm -limm32 -lole32 -loleaut32 -lversion -luuid -ladvapi32 -lsetupapi -lshell32 -lhid -ldinput8 -lcfgmgr32 -Wl,--end-group"
cmake --build win
```

Compter 40 minutes pour le premier passage sur 2 cœurs. Ensuite, une modification du moteur prend
moins d'une minute. **Ne changez pas les options C++ globales** : tout le code du jeu serait recompilé.

`-DPS3RECOMP_X86_LEVEL=x86-64-v3` compile le runtime en AVX2 (`-march=x86-64-v3`). Les mesures à partir
de la v16 l'utilisent. Il faut un processeur avec AVX2 et FMA, comme pour les jobs SPU (`-mavx2 -mfma`).

`-enable-misched=false` contourne un plantage de clang 18.

## 5. Dossier du jeu

```
Persona5Recomp.exe
LANCER.bat
REGLAGES.txt           (facultatif)
input\EBOOT.elf
Game\PS3_GAME\...      (contenu du disque)
```

Le `.bat` règle aussi `PS3RECOMP_REMAP_FLAT=1`, `RSX_ENCODE_THREAD=1` et `SPU_FLOAT_RZ=1`, nécessaires pour
retrouver les mêmes performances.

Le `.bat` crée le reste (`hdd0`, `hdd1`, `logs`, `shaders`).

## 6. Corrections principales du toolkit

- **Brouillard RSX** : `fog.y` est maintenant le facteur de brouillard (modes linéaire, exp, exp2) et non plus la distance. Sans ça, l'écran-titre était entièrement blanc.
- **Jobs SPURS JobQueue** : `dmaTag` de 0 à 2, chargement en 0x1000, pointeur d'interface du CRT, jobs recompilés retrouvés par leur adresse.
- **MinGW** : variables locales aux threads, relocalisation (ASLR), en-têtes D3D12.
- **Manettes** : SDL3 lié statiquement.
