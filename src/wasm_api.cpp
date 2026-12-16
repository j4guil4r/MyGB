#include <cstddef>
#include <cstdint>
#include <exception>
#include <iostream>
#include <memory>

#ifdef __EMSCRIPTEN__
#include <emscripten/emscripten.h>
#else
#define EMSCRIPTEN_KEEPALIVE
#endif

#include "bus.h"
#include "cpu.h"

namespace {

constexpr long long MAX_CYCLES_PER_FRAME = 70224;

struct EmulatorState {
    Bus bus;
    CPU cpu;
    bool romLoaded = false;
    bool faulted = false;

    EmulatorState() : bus(), cpu(bus) {
        cpu.reset();
    }
};

std::unique_ptr<EmulatorState> g_emulator;

} // namespace

extern "C" {

EMSCRIPTEN_KEEPALIVE void gb_init() {
    g_emulator = std::make_unique<EmulatorState>();
}

EMSCRIPTEN_KEEPALIVE bool gb_load_rom(const uint8_t* data, size_t size) {
    g_emulator = std::make_unique<EmulatorState>();
    g_emulator->romLoaded = g_emulator->bus.cartridge.loadROM(data, size);
    return g_emulator->romLoaded;
}

EMSCRIPTEN_KEEPALIVE void gb_step_frame() {
    if (!g_emulator || !g_emulator->romLoaded || g_emulator->faulted) {
        return;
    }

    long long cyclesThisFrame = 0;
    g_emulator->bus.ppu.frameReady = false;

    try {
        while (!g_emulator->bus.ppu.frameReady && cyclesThisFrame < MAX_CYCLES_PER_FRAME) {
            const long long cyclesBefore = g_emulator->cpu.getCycles();
            g_emulator->cpu.step();
            g_emulator->cpu.handleInterrupts();
            cyclesThisFrame += g_emulator->cpu.getCycles() - cyclesBefore;
        }
        g_emulator->bus.ppu.frameReady = false;
    } catch (const std::exception& e) {
        g_emulator->faulted = true;
        std::cerr << "[MyGB WASM] Error durante la emulación: " << e.what() << "\n";
    }
}

EMSCRIPTEN_KEEPALIVE const uint32_t* gb_get_framebuffer() {
    if (!g_emulator) {
        return nullptr;
    }
    return g_emulator->bus.ppu.framebuffer.data();
}

EMSCRIPTEN_KEEPALIVE void gb_set_button(int button, bool pressed) {
    if (!g_emulator || button < 0 || button > 7) {
        return;
    }

    Byte* targetReg = nullptr;
    Byte mask = 0;

    if (button < 4) {
        // 0=Right, 1=Left, 2=Up, 3=Down
        targetReg = &g_emulator->bus.joypadDir;
        mask = static_cast<Byte>(1 << button);
    } else {
        // 4=A, 5=B, 6=Select, 7=Start
        targetReg = &g_emulator->bus.joypadAction;
        mask = static_cast<Byte>(1 << (button - 4));
    }

    if (pressed) {
        const bool wasReleased = (*targetReg & mask) != 0;
        *targetReg &= static_cast<Byte>(~mask);
        if (wasReleased) {
            g_emulator->bus.requestInterrupt(4);
        }
    } else {
        *targetReg |= mask;
    }
}

EMSCRIPTEN_KEEPALIVE size_t gb_get_audio_samples(float* outBuffer, size_t maxSamples) {
    if (!g_emulator || !outBuffer || maxSamples == 0) {
        return 0;
    }
    return g_emulator->bus.apu.readAudioSamples(outBuffer, maxSamples);
}

} // extern "C"
