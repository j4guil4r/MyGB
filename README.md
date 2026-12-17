# MyGB

Emulador de Game Boy (DMG) escrito en C++20. Corre de forma nativa en Linux (SDL2) y en el navegador mediante WebAssembly.

**[Probar en el navegador](https://j4guil4r.github.io/MyGB/)** — las ROMs (`.gb`) se cargan localmente en memoria sin enviarse a ningún servidor.

| *Super Mario Land* | *Tetris* | *Pokémon Red/Blue* |
| :---: | :---: | :---: |
| ![Super Mario Land](docs/media/mario.png) | ![Tetris](docs/media/tetris.png) | ![Pokémon Red/Blue](docs/media/pokemon.png) |

## Alcance

- CPU Sharp LR35902, PPU, APU y timers sincronizados a nivel de M-ciclo (4 T-ciclos).
- Audio estéreo de 4 canales a 44.1 kHz (2 ondas cuadradas, wave y ruido).
- Cartuchos ROM Only, MBC1 y MBC3 (persistencia en `.sav` en la versión nativa).
- Core headless sin dependencias de SDL2 ni del sistema operativo, compartido entre el ejecutable nativo y el build de WebAssembly.

## Compilación y uso

### Linux (nativo)

Probado en Ubuntu, Pop!_OS y Debian:

```bash
sudo apt update && sudo apt install -y build-essential cmake libsdl2-dev
cmake -B build -DCMAKE_BUILD_TYPE=Release && cmake --build build -j$(nproc)
./build/MyGB ruta/al/juego.gb
```

### Web (local)

Requiere [Emscripten](https://emscripten.org/) y Node.js:

```bash
./build_web.sh
cd web && npm install && npx tsc
python3 -m http.server 8080
```

### Controles

| Tecla | Botón |
| :---: | :--- |
| `↑` `↓` `←` `→` | D-Pad |
| `Z` | A |
| `X` | B |
| `A` | Select |
| `S` | Start |

## Tests y rendimiento

En modo headless (`-O3`, *Super Mario Land*, 6000 frames), `MyGB_Benchmark` promedia **~4,160 FPS (~69.7x)** con **~4.2 MB** de RAM física (RSS).

| Suite de Blargg | Resultado |
| :--- | :--- |
| `cpu_instrs` (01–11) | OK (11/11) |
| `instr_timing` | OK |
| `mem_timing` y `mem_timing-2` | OK (6/6) |
| `dmg_sound` | OK |
| `oam_bug` / `halt_bug` | Parcial (`oam_bug` 1, 2, 3 y 6) |

Para correr la suite de tests o el benchmark localmente:

```bash
# Tests de Blargg (archivo .gb o carpeta)
./build/MyGB_Tests <ruta_rom_o_carpeta>

# Benchmark headless (6000 frames)
cmake -B build-profile -DCMAKE_BUILD_TYPE=Profile && cmake --build build-profile -j$(nproc)
./build-profile/MyGB_Benchmark <ruta_rom> 6000
```

## Licencia

[MIT](LICENSE)

