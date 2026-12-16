#pragma once
#include <cstddef>
#include <vector>
#include <string>
#include <cstdint>
#include <memory>
#include "types.h"
#include "mbc/mbc.h"

class Cartridge {
public:
    using RomMappingCallback = void (*)(void*);

private:
    std::vector<Byte> rom;
    std::vector<Byte> externalRAM;

    // Metadatos del header
    std::string title;
    Byte cartridgeType; // chip mbc
    Byte romSize; // peso | paginas de 16KB
    Byte ramSize; // si existe, tamaño de ram

    void parseHeader();

    // --- Persistencia ---
    std::string saveFilepath;
    bool hasBattery = false;
    void loadBattery();

    // --- El Polimorfismo mbc ---
    std::unique_ptr<MBC> mbc;

    RomMappingCallback romMappingCallback = nullptr;
    void* romMappingContext = nullptr;
    void notifyRomMappingChanged() const;

public:
    Cartridge();
    ~Cartridge();

    bool loadROM(const std::string& filepath);
    bool loadROM(const uint8_t* data, size_t size);
    void saveBattery();
    Byte read(Word address) const;
    void write(Word address, Byte value);

    void setRomMappingCallback(RomMappingCallback callback, void* context) noexcept;

    [[nodiscard]] const Byte* getRomData() const noexcept { return rom.data(); }
    [[nodiscard]] size_t getRomSize() const noexcept { return rom.size(); }
    [[nodiscard]] size_t getRomBank0Offset() const;
    [[nodiscard]] size_t getRomBankNOffset() const;

    // getters
    std::string getTitle() const {return title;}
    Byte getType() const {return cartridgeType;}
};