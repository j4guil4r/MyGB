#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>
#include <string>
#include <iostream>
#include <fstream>
#include "types.h"
#include "ppu.h"
#include "apu.h"
#include "cartridge.h"

class Bus {
public:
    PPU ppu;
    APU apu;

    Bus();
    ~Bus() = default;
    Bus(const Bus&) = delete;
    Bus& operator=(const Bus&) = delete;

    Cartridge cartridge;    

    [[nodiscard]] inline Byte read(Word addr) const {
        if (const uint8_t* page = readPage[addr >> 8]) {
            return page[addr & 0x00FF];
        }
        return readSlow(addr);
    }
    void write(Word addr, Byte data);

    [[nodiscard]] inline Byte getIE() const noexcept { return ieRegister; }
    [[nodiscard]] inline Byte getIF() const noexcept { return ifRegister; }

    std::string getSerialOutput () const;
    //void clearSerialOutput() { serialOutput = ""; }

    // --- MEMORIAS INTERNAS ---

    // VRAM (8KB) - Gráficos (Tiles y Mapas)
    // Rango: 8000 - 9FFF
    std::array<Byte, 8 * 1024> vram;

    // WRAM (8KB) - RAM de trabajo (Variables del juego)
    // Rango: C000 - DFFF
    std::array<Byte, 8 * 1024> wram;

    // OAM (160 bytes) - Memoria de Sprites
    // Rango: FE00 - FE9F (40 sprites * 4 bytes)
    std::array<Byte, 160> oam;

    // HRAM (127 bytes) - High RAM (Variables ultra rápidas)
    // Rango: FF80 - FFFE
    std::array<Byte, 127> hram;

    // Interrupt Enable Register (FFFF)
    Byte ieRegister = 0;
    Byte ifRegister = 0; // 0xFF0F - Interrupt Flag

    // --- TIMERS ---
    //Byte div = 0;   // 0xFF04 - Divider Register (Incrementa siempre)
    Byte tima = 0;  // 0xFF05 - Timer Counter (El que dispara la interrupción)
    Byte tma = 0;   // 0xFF06 - Timer Modulo (Valor de recarga)
    Byte tac = 0;   // 0xFF07 - Timer Control (Velocidad y On/Off)
    int timaOverflowDelay = 0;

    // Contadores internos para gestionar la frecuencia
    // La GB corre a 4194304 Hz.
    //long long divCounter = 0;   // Acumulador para el registro DIV
    //long long timerCounter = 0; // Acumulador para el registro TIMA

    void updateTimers(long long cycles);
    Word internalDiv = 0;

    bool getTimerEdge(uint16_t currentDiv, Byte currentTac) {
        bool enable = (currentTac & 0x04) != 0;
        int bit = 0;
        switch (currentTac & 0x03) {
            case 0: bit = 9; break; // 4096 Hz
            case 1: bit = 3; break; // 262144 Hz
            case 2: bit = 5; break; // 65536 Hz
            case 3: bit = 7; break; // 16384 Hz
        }
        return ((currentDiv >> bit) & 1) && enable;
    }

    void requestInterrupt(int bit);
    
    // --- JOYPAD ---
    // Inicializamos todo en 0x0F (puros 1s en los 4 bits bajos = nada presionado)
    Byte joypadDir = 0x0F;    // Flechas: Abajo(3), Arriba(2), Izquierda(1), Derecha(0)
    Byte joypadAction = 0x0F; // Acción: Start(3), Select(2), B(1), A(0)
    Byte joypadSelect = 0xCF; // Lo que el juego nos pide leer (Bits 4 y 5)

    //uint64_t systemCycles = 0;
private:
    std::array<const uint8_t*, 256> readPage{};
    const uint8_t* cachedRomData = nullptr;
    size_t cachedRomSize = 0;
    size_t cachedBank0Offset = static_cast<size_t>(-1);
    size_t cachedBankNOffset = static_cast<size_t>(-1);

    [[nodiscard]] Byte readSlow(Word addr) const;
    void updateRomPages();
    static void onRomMappingChanged(void* context);

    std::string serialOutput = "";
    Byte serialData = 0x00;
};