#include <cctype>
#include <charconv>
#include <chrono>
#include <cstdint>
#include <exception>
#include <filesystem>
#include <iomanip>
#include <iostream>
#include <limits>
#include <string>
#include <string_view>

#include "bus.h"
#include "cpu.h"

namespace fs = std::filesystem;

namespace {

constexpr long long CYCLES_PER_FRAME = 70224;
constexpr long long DEFAULT_FRAMES = 3600;
constexpr double REAL_HARDWARE_FPS = 59.7275;

void printUsage(const char* programName) {
    std::cout << "Uso: " << programName << " <ruta_a_rom.gb> [frames]\n\n"
              << "Opciones:\n"
              << "  ruta_a_rom.gb   Ruta al archivo ROM de Game Boy.\n"
              << "  frames          Cantidad de frames a simular (por defecto: "
              << DEFAULT_FRAMES << ").\n"
              << "  -h, --help      Muestra esta ayuda.\n";
}

bool parseFrameCount(std::string_view arg, long long& outFrames) {
    if (arg.empty()) {
        return false;
    }

    long long parsed = 0;
    const char* begin = arg.data();
    const char* end = arg.data() + arg.size();
    const auto [ptr, ec] = std::from_chars(begin, end, parsed);

    if (ec != std::errc{} || ptr != end || parsed <= 0) {
        return false;
    }

    constexpr long long maxSafeFrames =
        std::numeric_limits<long long>::max() / CYCLES_PER_FRAME;
    if (parsed > maxSafeFrames) {
        return false;
    }

    outFrames = parsed;
    return true;
}

std::string sanitizeTitle(std::string_view rawTitle) {
    std::string clean;
    clean.reserve(rawTitle.size());
    for (unsigned char c : rawTitle) {
        if (std::isprint(c)) {
            clean.push_back(static_cast<char>(c));
        }
    }
    return clean;
}

} // namespace

int main(int argc, char* argv[]) {
    if (argc >= 2) {
        const std::string_view firstArg(argv[1]);
        if (firstArg == "-h" || firstArg == "--help") {
            printUsage(argv[0]);
            return 0;
        }
    }

    if (argc < 2 || argc > 3) {
        std::cerr << "Error: Argumentos inválidos.\n\n";
        printUsage(argv[0]);
        return 1;
    }

    const fs::path romPath(argv[1]);
    if (!fs::exists(romPath) || !fs::is_regular_file(romPath)) {
        std::cerr << "Error: No se encontró un archivo ROM válido en: "
                  << romPath.string() << "\n";
        return 1;
    }

    long long totalFrames = DEFAULT_FRAMES;
    if (argc == 3 && !parseFrameCount(argv[2], totalFrames)) {
        std::cerr << "Error: La cantidad de frames debe ser un entero positivo válido: '"
                  << argv[2] << "'\n";
        return 1;
    }

    Bus gbBus;
    if (!gbBus.cartridge.loadROM(romPath.string())) {
        std::cerr << "Error: No se pudo cargar la ROM: " << romPath.string() << "\n";
        return 1;
    }

    CPU cpu(gbBus);
    cpu.reset();

    const std::string romTitle = sanitizeTitle(gbBus.cartridge.getTitle());

    std::cout << "=== MyGB Benchmark (Headless) ===\n"
              << "ROM:              " << romPath.string();
    if (!romTitle.empty()) {
        std::cout << " (" << romTitle << ")";
    }
    std::cout << "\n"
              << "Frames a simular: " << totalFrames << " ("
              << std::fixed << std::setprecision(2)
              << (static_cast<double>(totalFrames) / REAL_HARDWARE_FPS)
              << " s de tiempo real)\n"
              << "Ejecutando...\n";

    try {
        const long long initialCycles = cpu.getCycles();
        const auto startTime = std::chrono::steady_clock::now();

        for (long long frame = 0; frame < totalFrames; ++frame) {
            const long long targetCycles =
                initialCycles + (frame + 1) * CYCLES_PER_FRAME;

            while (cpu.getCycles() < targetCycles) {
                cpu.step();
                cpu.handleInterrupts();
            }

            if (gbBus.ppu.frameReady) {
                gbBus.ppu.frameReady = false;
            }
            // Drena el buffer de audio por frame (equivalente headless a UI::syncAudio)
            gbBus.apu.clearAudioBuffer();
        }

        const auto endTime = std::chrono::steady_clock::now();

        // Evita que optimizaciones agresivas descarten el estado generado por la PPU
        volatile uint32_t framebufferSink = gbBus.ppu.framebuffer[0];
        (void)framebufferSink;

        const double elapsedSeconds =
            std::chrono::duration<double>(endTime - startTime).count();
        const double avgFps = (elapsedSeconds > 0.0)
            ? (static_cast<double>(totalFrames) / elapsedSeconds)
            : 0.0;
        const double speedMultiplier = avgFps / REAL_HARDWARE_FPS;

        std::cout << "\n--- Resultados ---\n"
                  << std::fixed << std::setprecision(4)
                  << "Tiempo total:     " << elapsedSeconds << " s\n"
                  << std::setprecision(2)
                  << "FPS promedio:     " << avgFps << " FPS\n"
                  << "Multiplicador:    " << speedMultiplier
                  << "x (respecto a " << std::setprecision(4) << REAL_HARDWARE_FPS
                  << " FPS)\n";
    } catch (const std::exception& e) {
        std::cerr << "\nError durante la simulación: " << e.what() << "\n";
        return 1;
    }

    return 0;
}
