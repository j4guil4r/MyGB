#include "ppu.h"
#include <algorithm>
#include <cstddef>
#include <stdio.h>
#include <cmath>
#include <iostream>
constexpr uint32_t GB_COLOR_0 = 0xFFFFFFFF;  // Blanco
constexpr uint32_t GB_COLOR_1 = 0xFFAAAAAA;  // Gris claro
constexpr uint32_t GB_COLOR_2 = 0xFF555555;  // Gris oscuro
constexpr uint32_t GB_COLOR_3 = 0xFF000000;  // Negro

constexpr uint32_t GB_PALETTE[4] = {
    GB_COLOR_0,
    GB_COLOR_1,
    GB_COLOR_2,
    GB_COLOR_3
};


PPU::PPU() {
    reset();
}


PPU::~PPU(){}

inline int PPU::decode2bpp(Byte lo, Byte hi, int bit) {
    return ((hi >> bit) & 1) << 1 | ((lo >> bit) & 1);
}

inline Byte PPU::readVRAM(Word addr){
    return vram[addr - 0x8000];
}

// Devuelve el color ARGB final de un píxel específico dentro de un Tile
uint32_t PPU::getTilePixelColor(Byte tileNumber, Word tileDataBase, Byte line, Byte xPixel, Byte paletteReg) {
    // Calcular ubicación real del Tile
    Word tileLocation = tileDataBase;
    if (tileDataBase == 0x8000) {
        tileLocation += (tileNumber * 16);
    } else {
        tileLocation = 0x9000 + (static_cast<int8_t>(tileNumber) * 16);
    }

    // Leer los 2 bytes de la línea
    Byte data1 = readVRAM(tileLocation + (line * 2));
    Byte data2 = readVRAM(tileLocation + (line * 2) + 1);

    // Decodificar
    int colorBit = 7 - (xPixel % 8);
    int colorNum = decode2bpp(data1, data2, colorBit);

    // Aplicar paleta y retornar color final
    int paletteColor = (paletteReg >> (colorNum * 2)) & 0x03;
    return GB_PALETTE[paletteColor];
}

void PPU::reset() {
    framebuffer.fill(GB_COLOR_0); 
    frameReady = false;
}

// Helper para cambiar el modo sin destruir los otros bits importantes del STAT
void PPU::setMode(int mode) {
    // Apagamos los 2 bits más bajos (modo actual) y le hacemos OR con el nuevo modo
    stat = (stat & ~0x03) | (mode & 0x03);
}

void PPU::drawSprites() {
    // El bit 1 del LCDC (0xFF40) controla si los sprites son visibles.
    if ((lcdc & 0x02) == 0) return;

    // Tamaño: El bit 2 del LCDC dice si son de 8x8 (0) o de 8x16 (1) píxeles.
    int spriteHeight = (lcdc & 0x04) ? 16 : 8;

    for (int sprite = 0; sprite < 40; sprite++) {
        // Obtenemos el índice base de este sprite en el arreglo OAM
        int index = sprite * 4;

        int yPos = oam[index] - 16;
        int xPos = oam[index + 1] - 8;
        Byte tileIndex = oam[index + 2];
        Byte attributes = oam[index + 3];

        // ¿Este Sprite cruza la línea (LY) que estamos dibujando ahora mismo?
        if (ly >= yPos && ly < (yPos + spriteHeight)) {
            
            // Extraemos las banderas de los Atributos
            bool flipY = (attributes & 0x40) != 0;
            bool flipX = (attributes & 0x20) != 0;
            bool objBehindBg = (attributes & 0x80) != 0;
            
            // ¿Qué paleta usa? (OBP0 u OBP1)
            Byte palette = (attributes & 0x10) ? obp1 : obp0;

            // Calcular qué fila del Sprite (de la 0 a la 7 o 15) estamos dibujando
            int line = ly - yPos;

            // Si el sprite está volteado de cabeza (Flip Y), leemos la línea desde abajo
            if (flipY) {
                line = (spriteHeight - 1) - line;
            }

            // Si es un sprite de 8x16, el hardware ignora el bit más bajo del tileIndex
            if (spriteHeight == 16) {
                tileIndex &= 0xFE; // Forzamos a que sea un número par
            }

            // Buscar los 2 bytes que forman la línea en la VRAM (0x8000)
            Word tileLocation = 0x8000 + (tileIndex * 16);
            Byte data1 = vram[(tileLocation + (line * 2)) - 0x8000];
            Byte data2 = vram[(tileLocation + (line * 2) + 1) - 0x8000];

            // Dibujar los 8 píxeles horizontales de este Sprite
            for (int tilePixel = 7; tilePixel >= 0; tilePixel--) {
                
                // Calculamos en qué coordenada X de la pantalla cae este píxel
                int colorBit = tilePixel;
                
                // Si el sprite está espejado horizontalmente (Flip X), leemos los bits al revés
                if (flipX) {
                    colorBit = 7 - colorBit;
                }

                int pixelX = xPos + (7 - tilePixel);

                // Evitamos dibujar píxeles que caen fuera de la pantalla
                if (pixelX < 0 || pixelX >= 160) continue;

                // Extraemos el color ID (igual que con el fondo)
                int colorNum = decode2bpp(data1, data2, colorBit);

                // El Color 0 es transparente en los Sprites
                if (colorNum == 0) continue;

                // Determinar el color final usando la paleta seleccionada
                int paletteColor = (palette >> (colorNum * 2)) & 0x03;
                
                uint32_t finalColor = GB_PALETTE[paletteColor];

                // Prioridad Z: ¿El sprite va detrás del fondo?
                // Si objBehindBg es true, el sprite SOLO se dibuja si el píxel del fondo era color 0 (blanco)
                if (objBehindBg) {
                    uint32_t bgColor = framebuffer[(ly * GB_WIDTH) + pixelX];
                    if (bgColor != GB_COLOR_0) continue;
                }

                // Finalmente, plasmamos el píxel en el lienzo
                framebuffer[(ly * GB_WIDTH) + pixelX] = finalColor;
            }
        }
    }
}

void PPU::drawScanline() {
    uint32_t* rowPtr = &framebuffer[static_cast<size_t>(ly) * GB_WIDTH];

    // El bit 0 del registro LCDC (0xFF40) controla si el fondo se dibuja o no.
    if ((lcdc & 0x01) == 0) {
        std::fill_n(rowPtr, GB_WIDTH, GB_COLOR_0);
        return;
    }

    const uint32_t bgPalette[4] = {
        GB_PALETTE[bgp & 0x03],
        GB_PALETTE[(bgp >> 2) & 0x03],
        GB_PALETTE[(bgp >> 4) & 0x03],
        GB_PALETTE[(bgp >> 6) & 0x03]
    };

    const Word tileMapBase = (lcdc & 0x08) ? 0x9C00 : 0x9800;
    const bool unsignedTileData = (lcdc & 0x10) != 0;
    const Byte yPos = static_cast<Byte>(ly + scy);
    const size_t tileMapRow = static_cast<size_t>(tileMapBase - 0x8000) + ((yPos >> 3) * 32);
    const size_t lineByteOffset = static_cast<size_t>(yPos & 0x07) * 2;

    Byte xPos = scx;
    Byte data1 = 0;
    Byte data2 = 0;

    auto fetchTile = [&](Byte xCoord) {
        const Byte tileNumber = vram[tileMapRow + (xCoord >> 3)];
        const size_t tileOffset = unsignedTileData
            ? static_cast<size_t>(tileNumber) * 16
            : static_cast<size_t>(0x1000 + (static_cast<int8_t>(tileNumber) * 16));
        data1 = vram[tileOffset + lineByteOffset];
        data2 = vram[tileOffset + lineByteOffset + 1];
    };

    fetchTile(xPos);
    for (int x = 0; x < GB_WIDTH; ++x) {
        if (x > 0 && (xPos & 0x07) == 0) {
            fetchTile(xPos);
        }
        const int colorBit = 7 - (xPos & 0x07);
        const int colorNum = (((data2 >> colorBit) & 1) << 1) | ((data1 >> colorBit) & 1);
        rowPtr[x] = bgPalette[colorNum];
        ++xPos;
    }
}

void PPU::drawWindow() {
    // 1. ¿Está encendida la Ventana?
    // El bit 5 del LCDC (0xFF40) controla si la ventana es visible.
    if ((lcdc & 0x20) == 0) return;

    // 2. ¿La línea que estamos dibujando ahora mismo (LY) cruzó el borde de la ventana (WY)?
    if (ly < wy) return; // Si la ventana empieza más abajo, no hacemos nada todavía

    // 3. ¿Dónde está el Mapa de la Ventana?
    // El bit 6 del LCDC nos dice si el mapa base está en 0x9800 o 0x9C00
    Word tileMapBase = (lcdc & 0x40) ? 0x9C00 : 0x9800;

    // 4. ¿Dónde están los gráficos? (Igual que el fondo, bit 4)
    Word tileDataBase = (lcdc & 0x10) ? 0x8000 : 0x8800;

    // La posición Y interna de la ventana (desde su propio "borde superior")
    Byte windowY = ly - wy;
    
    // Calculamos qué fila de Tiles del mapa nos toca leer
    Word tileRow = (windowY / 8) * 32;

    int realWx = wx - 7;

    // 5. Dibujar los 160 píxeles de la línea
    for (int x = 0; x < GB_WIDTH; x++) {
        if (x < realWx) continue;

        Byte windowX = x - realWx;
        Word tileAddress = tileMapBase + tileRow + (windowX >> 3);
        
        Byte tileNumber = readVRAM(tileAddress);
        Byte line = windowY % 8;

        framebuffer[(ly * GB_WIDTH) + x] = getTilePixelColor(tileNumber, tileDataBase, line, windowX, bgp);
    }
}


void PPU::step(int cycles) {
    if (!(lcdc & 0x80)) {
        dots = 0;
        ly = 0;
        currentMode = PPUMode::HBlank;
        stat = (stat & ~0x03);
        return;
    }

    dots += cycles;
    bool stateChanged = false;

    switch (currentMode) {
        case PPUMode::OAM:
            if (dots >= 80) {
                dots -= 80;
                currentMode = PPUMode::Transfer;
                stateChanged = true;
            }
            break;

        case PPUMode::Transfer:
            if (dots >= 172) {
                dots -= 172;
                currentMode = PPUMode::HBlank;
                drawScanline(); 
                drawWindow();
                drawSprites();
                stateChanged = true;
            }
            break;

        case PPUMode::HBlank:
            if (dots >= 204) {
                dots -= 204;
                ly++;

                if (ly == 144) {
                    currentMode = PPUMode::VBlank;
                    frameReady = true;
                    requestVBlankInterrupt = true;
                } else {
                    currentMode = PPUMode::OAM;
                }
                stateChanged = true;
            }
            break;

        case PPUMode::VBlank:
            if (dots >= 456) {
                dots -= 456;
                ly++;

                if (ly > 153) {
                    ly = 0;
                    currentMode = PPUMode::OAM;
                }
                stateChanged = true;
            }
            break;
    }

    if (stateChanged) {
        setMode(static_cast<Byte>(currentMode));
        updateStatInterrupt();
    }
}

Byte PPU::read(Word address) const {
    if (address >= 0x8000 && address <= 0x9FFF) return vram[address - 0x8000];
    if (address >= 0xFE00 && address <= 0xFE9F) return oam[address - 0xFE00];
    
    switch (address) {
        case 0xFF40: return lcdc;
        case 0xFF41: return stat;
        case 0xFF42: return scy;
        case 0xFF43: return scx;
        case 0xFF44: return ly;
        case 0xFF45: return lyc;
        case 0xFF46: return dma;
        case 0xFF47: return bgp;
        case 0xFF48: return obp0;
        case 0xFF49: return obp1;
        case 0xFF4A: return wy;
        case 0xFF4B: return wx;
    }
    return 0xFF;
}

void PPU::write(Word address, Byte value) {
    if (address >= 0x8000 && address <= 0x9FFF) { vram[address - 0x8000] = value; return; }
    if (address >= 0xFE00 && address <= 0xFE9F) { oam[address - 0xFE00] = value; return; }
    
    switch (address) {
        case 0xFF40: {
            bool wasOn = (lcdc & 0x80) != 0;
            bool isOn = (value & 0x80) != 0;

            if (!wasOn && isOn) {
                dots = 4;
                ly = 0;
                currentMode = PPUMode::OAM;
                setMode(static_cast<Byte>(currentMode));
                updateStatInterrupt();
            } else if (wasOn && !isOn) {
                dots = 0;
                ly = 0;
                currentMode = PPUMode::HBlank;
                stat = (stat & ~0x03);
            }
            lcdc = value; 
            break;
        }
        case 0xFF41: 
            stat = (value & 0xF8) | (stat & 0x07) | 0x80; 
            updateStatInterrupt();
            break;
        case 0xFF42: scy = value; break;
        case 0xFF43: scx = value; break;
        case 0xFF44: break;
        case 0xFF45: 
            lyc = value; 
            updateStatInterrupt();
            break;
        case 0xFF46: dma = value; break;
        case 0xFF47: bgp = value; break;
        case 0xFF48: obp0 = value; break;
        case 0xFF49: obp1 = value; break;
        case 0xFF4A: wy = value; break;
        case 0xFF4B: wx = value; break;
    }
}

void PPU::updateStatInterrupt() {
    if (ly == lyc) {
        stat |= 0x04;
    } else {
        stat &= ~0x04;
    }

    bool currentStatLine = false;
    if ((stat & 0x40) && (stat & 0x04)) currentStatLine = true;
    if ((stat & 0x20) && currentMode == PPUMode::OAM) currentStatLine = true;
    if ((stat & 0x10) && currentMode == PPUMode::VBlank) currentStatLine = true;
    if ((stat & 0x08) && currentMode == PPUMode::HBlank) currentStatLine = true;

    if (currentStatLine && !prevStatLine) {
        requestStatInterrupt = true;
    }
    prevStatLine = currentStatLine;
}

void PPU::triggerOamBug(Word address, int offset, OamBugPattern pattern) {
    if (address < 0xFE00 || address > 0xFEFF) return; 

    bool isLcdOn = (lcdc & 0x80) != 0;
    if (!isLcdOn) return;
    int active_dots = dots - offset;
    
    if (ly >= 144) return; 
    if (active_dots < 0 || active_dots >= 80) return; 
    
    int row = active_dots / 4; 
    if (row <= 0 || row >= 20) return; 
    
    auto readWord = [&](int r, int wordIdx) -> Word {
        int base = r * 8 + wordIdx * 2;
        return oam[base] | (oam[base + 1] << 8);
    };
    
    auto writeWord = [&](int r, int wordIdx, Word val) {
        int base = r * 8 + wordIdx * 2;
        oam[base] = val & 0xFF;
        oam[base + 1] = val >> 8;
    };

    Word a = readWord(row, 0);
    Word b = readWord(row - 1, 0);
    Word c = readWord(row - 1, 2);
    Word new_a = 0;

    if (pattern == OamBugPattern::WRITE) {
        new_a = ((a ^ c) & (b ^ c)) ^ c;
    } else {
        new_a = b | (a & c);
    }

    writeWord(row, 0, new_a);
    writeWord(row, 1, readWord(row - 1, 1));
    writeWord(row, 2, c); 
    writeWord(row, 3, readWord(row - 1, 3));
}

/*// PPU.cpp o Bus.cpp
void PPU::triggerOamBug(Word address) { // <-- ¡Adiós offset!
    // Si no estamos en Modo 2 (OAM Search) o la LCD está apagada, no hay bug.
    if (currentMode != PPUMode::OAM || !(lcdc & 0x80)) return;
    
    // Si la dirección de 16 bits no está en OAM, no hay cruce de cables.
    if (address < 0xFE00 || address > 0xFEFF) return;

    // Aquí `dots` ya es exacto, porque la CPU lo sincronizó con tick()
    int row = dots / 4; 
    
    if (row < 0 || row >= 20) return;
    int base = row * 8;

    Byte b0 = oam[base + 0];
    Byte b1 = oam[base + 1];
    Byte b2 = oam[base + 2];
    Byte b3 = oam[base + 3];

    oam[base + 0] = b0; 
    oam[base + 1] = b1; 
    oam[base + 2] = b0;
    oam[base + 3] = b1;
    oam[base + 4] = b2;
    oam[base + 5] = b3;
    oam[base + 6] = b0;
    oam[base + 7] = b1;
}*/