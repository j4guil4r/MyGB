# MyGB

**Emulador de Game Boy (DMG) escrito desde cero en C++20: preciso a nivel de M-ciclo, headless y capaz de correr a >65x velocidad real.**

<div align="center">

![C++20](https://img.shields.io/badge/C%2B%2B-20-00599C?style=flat-square&logo=cplusplus&logoColor=white)
![CMake](https://img.shields.io/badge/CMake-3.28%2B-064F8C?style=flat-square&logo=cmake&logoColor=white)
![SDL2](https://img.shields.io/badge/Frontend-SDL2-1B4F72?style=flat-square)
![Platform](https://img.shields.io/badge/Platform-Linux-FCC624?style=flat-square&logo=linux&logoColor=black)
![License](https://img.shields.io/badge/License-MIT-2EA44F?style=flat-square)

<br>

| *Super Mario Land* | *Tetris* | *Pokémon Red/Blue* |
| :---: | :---: | :---: |
| ![Super Mario Land](docs/media/mario.png) | ![Tetris](docs/media/tetris.png) | ![Pokémon Red/Blue](docs/media/pokemon.png) |

</div>


---

## Características

- **Precisión a nivel de M-ciclo:** CPU (Sharp LR35902), PPU, APU y Timers sincronizados estrictamente cada 4 T-ciclos.
- **Audio completo de 4 canales:** 2 ondas cuadradas (con *sweep* y envolvente), canal Wave y ruido LFSR con mezcla estéreo a 44.1 kHz.
- **Cartuchos y guardado:** Soporte para ROM Only, **MBC1** y **MBC3** con persistencia automática en archivos `.sav`.
- **Core 100% desacoplado:** El motor no depende de SDL2 ni del sistema operativo, listo para compilarse a WebAssembly.
- **Alto rendimiento:** **~4,160 FPS (~69.7x)** y **~4.2 MB de RAM** en modo headless (`Release`/`Profile`).

---

## Instalación y Uso (Linux)

Probado en **Ubuntu / Pop!_OS / Debian**.

```bash
# 1. Instalar dependencias
sudo apt update && sudo apt install -y build-essential cmake libsdl2-dev

# 2. Compilar en modo Release
cmake -B build -DCMAKE_BUILD_TYPE=Release && cmake --build build -j$(nproc)

# 3. Jugar
./build/MyGB ruta/al/juego.gb
```

### Controles

| Tecla | Botón Game Boy |
| :---: | :--- |
| `↑` `↓` `←` `→` | Cruceta (D-Pad) |
| `Z` | **A** |
| `X` | **B** |
| `A` | **Select** |
| `S` | **Start** |

---

## Validación y Rendimiento

| Métrica (`MyGB_Benchmark`, *Super Mario Land*, 6000 frames) | Resultado |
| :--- | :--- |
| Velocidad promedio (headless, `-O3`) | **~4,160 FPS (~69.7x)** |
| Memoria física (RSS) | **~4.2 MB** |
| Dependencias de `libSDL2` en el core | **0** |

| Suite de Blargg | Estado | Notas |
| :--- | :---: | :--- |
| `cpu_instrs` (01–11) | ✅ | 11/11 aprobados |
| `instr_timing` | ✅ | Aprobado |
| `mem_timing` y `mem_timing-2` | ✅ | 6/6 aprobados |
| `dmg_sound` | ✅ | Audio DMG validado |
| `halt_bug` / `oam_bug` | 🟡 | Parcial (`oam_bug` 1, 2, 3 y 6 aprobados) |

<details>
<summary><strong>Arquitectura interna, tests y opciones de compilación</strong></summary>

### Diagrama de Arquitectura

```mermaid
flowchart LR
    subgraph Frontend["Frontend (SDL2 / Futuro WASM)"]
        UI["UI (src/ui.cpp)"]
        VideoOut["Video (SDL2 / Canvas)"]
        AudioOut["Audio (44.1 kHz f32)"]
        Input["Teclado -> Joypad"]
    end

    subgraph Core["Core Headless (Sin SDL2)"]
        CPU["CPU LR35902 (tick = 4 T-cycles)"]
        Bus["Bus (Page Table O(1)) + Timers"]
        PPU["PPU (Framebuffer 160x144)"]
        APU["APU 4 Canales (Ring Buffer)"]
        Cart["Cartridge (MBC1 / MBC3 + .sav)"]
    end

    Input --> Bus
    CPU <--> Bus
    CPU --> PPU
    CPU --> APU
    Bus <--> Cart
    PPU --> UI
    APU --> UI
    UI --> VideoOut
    UI --> AudioOut
```

### Modos de compilación y ejecutables adicionales

- **Compilar para profiling (`perf` / `callgrind`):**
  ```bash
  cmake -B build-profile -DCMAKE_BUILD_TYPE=Profile && cmake --build build-profile -j$(nproc)
  ```
- **Ejecutar suite de tests de Blargg (archivo `.gb` o directorio):**
  ```bash
  ./build/MyGB_Tests <ruta_rom_o_carpeta>
  ```
- **Ejecutar benchmark headless (6000 frames):**
  ```bash
  ./build-profile/MyGB_Benchmark <ruta_rom> 6000
  ```

</details>

---

## Roadmap

- [x] Core DMG cycle-accurate a nivel M-ciclo y APU de 4 canales
- [x] Desacoplamiento de SDL2 y optimización de rendimiento (>65x)
- [ ] Despliegue web con WebAssembly (Emscripten + HTML5 Canvas + Web Audio API)
- [ ] Migración de tests a GoogleTest (GTest) y resolución completa de `oam_bug`

---

## Licencia

Distribuido bajo la licencia [MIT](LICENSE).