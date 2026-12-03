#include "apu.h"
#include <iostream>
#include <algorithm>

APU::APU(){
    soundEnabled = true;
    channel1On = true;
    channel2On = false;
    channel3On = false;
    channel4On = false;
    sampleCounter = 0;

    NR10 = 0x80; NR11 = 0xBF; NR12 = 0xF3; NR13 = 0xFF; NR14 = 0xBF;
    NR21 = 0x3F; NR22 = 0x00; NR23 = 0xFF; NR24 = 0xBF;
    NR30 = 0x7F; NR31 = 0xFF; NR32 = 0x9F; NR33 = 0xFF; NR34 = 0xBF;
    NR41 = 0xFF; NR42 = 0x00; NR43 = 0x00; NR44 = 0xBF;
    NR50 = 0x77; NR51 = 0xF3;
    
    timer1 = 0;
    dutyPointer1 = 0;
    frequency1 = 0;
    volume1 = 0.0f;
    channel1On = false;

    currentVolume1 = 0;
    envelopeTimer1 = 0;
    envelopePeriod1 = 0;
    envelopeDirection1 = 0;

    sweepTimer1 = 0;
    sweepPeriod1 = 0;
    sweepDirection1 = 0;
    sweepShift1 = 0;
    sweepEnabled1 = false;
    shadowFrequency1 = 0;

    lengthTimer1 = 0;
    lengthEnabled1 = false;
    lengthCounterTick1 = 0;
}

APU::~APU() = default;

void APU::resetSequencerPhase() {
    frameSequencerTimer = 8192;
    //frameSequencerStep = 0;
}

void APU::tickEnvelope(int& period, int& timer, int& currentVol, float& volFloat, int direction) {
    if (period > 0) {
        timer--;
        if (timer <= 0) {
            timer = period;
            int newVol = currentVol + direction;
            if (newVol >= 0 && newVol <= 15) {
                currentVol = newVol;
                volFloat = currentVol / 15.0f;
            } else {
                period = 0;
            }
        }
    }
}

void APU::tickLength(bool enabled, int& timer, bool& channelOn) {
    if (enabled && timer > 0) {
        timer--;
        if (timer == 0) channelOn = false;
    }
}

void APU::tickSweep() {
    sweepTimer1--;

    if (sweepTimer1 <= 0) {
        int currentPeriod = (NR10 >> 4) & 0x07;
        
        // El temporizador se recarga con el periodo actual
        sweepTimer1 = currentPeriod > 0 ? currentPeriod : 8;

        // Evaluamos usando la bandera guardada, pero con el periodo actual
        if (sweepEnabled1 && currentPeriod > 0) {
            int currentShift = NR10 & 0x07;
            int currentDir = (NR10 & 0x08) != 0 ? -1 : 1;

            if (currentDir == -1) {
                sweepHasCalculatedWithNegate = true;
            }

            int shiftAmount = shadowFrequency1 >> currentShift;
            int calculatedFreq = shadowFrequency1 + (currentDir * shiftAmount);

            // Verificación de Overflow principal
            if (calculatedFreq > 2047) {
                channel1On = false; 
            } 
            else if (currentShift > 0) {
                // Aplicar la nueva frecuencia
                shadowFrequency1 = calculatedFreq;
                frequency1 = calculatedFreq;

                NR13 = calculatedFreq & 0xFF;
                NR14 = (NR14 & 0xF8) | ((calculatedFreq >> 8) & 0x07);

                int nextShiftAmount = shadowFrequency1 >> currentShift;
                int nextCalculatedFreq = shadowFrequency1 + (currentDir * nextShiftAmount);
                if (nextCalculatedFreq > 2047) {
                    channel1On = false;
                }
            }
        }
    }
}

Byte APU::read(Word address) const {
    if (address == 0xFF26) {
        Byte res = 0x70;
        if (soundEnabled) res |= 0x80;
        if (channel4On) res |= 0x08;
        if (channel3On) res |= 0x04;
        if (channel2On) res |= 0x02;
        if (channel1On) res |= 0x01;
        return res;
    }

    if (address >= 0xFF30 && address <= 0xFF3F) {
        if (channel3On && (NR30 & 0x80) != 0) {
            if (waveAccessWindow > 0) {
                return waveRam[wavePointer / 2];
            }
            return 0xFF; 
        }
        return waveRam[address - 0xFF30];
    }

    switch (address) {
        // --- Canal 1 ---
        case 0xFF10: return NR10 | 0x80;
        case 0xFF11: return NR11 | 0x3F;
        case 0xFF12: return NR12 | 0x00;
        case 0xFF13: return 0xFF;       
        case 0xFF14: return NR14 | 0xBF;
        
        // --- Canal 2 ---
        case 0xFF15: return 0xFF;
        case 0xFF16: return NR21 | 0x3F;
        case 0xFF17: return NR22 | 0x00;
        case 0xFF18: return 0xFF;       
        case 0xFF19: return NR24 | 0xBF;
        
        // --- Canal 3 ---
        case 0xFF1A: return NR30 | 0x7F;
        case 0xFF1B: return 0xFF;
        case 0xFF1C: return NR32 | 0x9F;
        case 0xFF1D: return 0xFF;
        case 0xFF1E: return NR34 | 0xBF;
        
        // --- Canal 4 ---
        case 0xFF1F: return 0xFF;
        case 0xFF20: return 0xFF;
        case 0xFF21: return NR42 | 0x00;
        case 0xFF22: return NR43 | 0x00;
        case 0xFF23: return NR44 | 0xBF;
        
        // --- Control de Paneo y Volumen ---
        case 0xFF24: return NR50 | 0x00;
        case 0xFF25: return NR51 | 0x00;
        default: return 0xFF;
    }
}

void APU::write(Word address, Byte value) {
    if (!soundEnabled && address != 0xFF26) {
        if (address >= 0xFF30 && address <= 0xFF3F) {
            waveRam[address - 0xFF30] = value;
        }
        else if (address == 0xFF11) {
            lengthTimer1 = 64 - (value & 0x3F);
        }
        else if (address == 0xFF16) {
            lengthTimer2 = 64 - (value & 0x3F);
        }
        else if (address == 0xFF1B) {
            lengthTimer3 = 256 - value;
        }
        else if (address == 0xFF20) {
            lengthTimer4 = 64 - (value & 0x3F);
        }
        
        return;
    }
    if (address == 0xFF26) {
        bool turningOn = (value & 0x80) != 0;

        if (!soundEnabled && turningOn) {
            frameSequencerStep = 0;
        }

        if (soundEnabled && !turningOn) {

            NR10 = 0; NR12 = 0; NR13 = 0; NR14 = 0;
            NR22 = 0; NR23 = 0; NR24 = 0;
            NR30 = 0; NR32 = 0; NR33 = 0; NR34 = 0;
            NR42 = 0; NR43 = 0; NR44 = 0;
            NR50 = 0; NR51 = 0;
            NR41 = 0;NR11 = 0;NR31 = 0;NR21 = 0;

            channel1On = false;
            channel2On = false;
            channel3On = false;
            channel4On = false;

            frequency1 = frequency2 = frequency3 = 0;
            lengthEnabled1 = lengthEnabled2 = lengthEnabled3 = lengthEnabled4 = false;
        }
        
        soundEnabled = turningOn;
        return; 
    }
    if (address >= 0xFF30 && address <= 0xFF3F) {
        if (channel3On && (NR30 & 0x80) != 0) {
            if (waveAccessWindow > 0) {
                waveRam[wavePointer / 2] = value; return;
            }
            return;
        }
        waveRam[address - 0xFF30] = value;
        return;
    }

    switch (address) {
        case 0xFF10: {
            bool wasNegate = (NR10 & 0x08) != 0;
            bool isNegate = (value & 0x08) != 0;
            
            NR10 = value; 

            if (wasNegate && !isNegate && sweepHasCalculatedWithNegate) {
                channel1On = false;
            }
            break;
        }
        case 0xFF11: 
            NR11 = value; 
            lengthTimer1 = 64 - (value & 0x3F);
            break;
        case 0xFF12: 
            NR12 = value;
            if ((NR12 & 0xF8) == 0) {
                channel1On = false;
            }
            break;
        case 0xFF13: 
            NR13 = value;
            frequency1 = (frequency1 & 0x0700) | NR13;
            break;
        case 0xFF14:{
            bool wasEnabled = (NR14 & 0x40) != 0;
            bool isEnabled = (value & 0x40) != 0;
            bool trigger = (value & 0x80) != 0;

            NR14 = value; 
            frequency1 = (frequency1 & 0x00FF) | ((NR14 & 0x07) << 8);
            lengthEnabled1 = isEnabled;

            bool isFirstHalf = (frameSequencerStep % 2 == 0);

            if (!wasEnabled && isEnabled && !isFirstHalf) {
                if (lengthTimer1 > 0) {
                    lengthTimer1--;
                    if (lengthTimer1 == 0 && !trigger) {
                        channel1On = false;
                    }
                }
            }
            
            
            // --- TRIGGER (Bit 7) ---
            if (trigger) {
                channel1On = ((NR12 & 0xF8) != 0);

                if (lengthTimer1 == 0) {
                    lengthTimer1 = 64;
                    if (isEnabled && !isFirstHalf) {
                        lengthTimer1 = 63;
                    }
                }

                currentVolume1 = (NR12 >> 4) & 0x0F;
                volume1 = currentVolume1/15.0f; // [0.0,1.0]

                envelopeDirection1 = (NR12 & 0x08) != 0 ? 1 : -1;
                envelopePeriod1 = NR12 & 0x07;
                envelopeTimer1 = envelopePeriod1;

                shadowFrequency1 = frequency1;
                sweepPeriod1 = (NR10 >> 4) & 0x07;
                sweepDirection1 = (NR10 & 0x08) != 0 ? -1 : 1;
                sweepShift1 = NR10 & 0x07;
                
                sweepTimer1 = sweepPeriod1 > 0 ? sweepPeriod1 : 8;
                sweepEnabled1 = (sweepPeriod1 > 0 || sweepShift1 > 0);

                sweepHasCalculatedWithNegate = false;

                if (sweepShift1 > 0) {
                    if (sweepDirection1 == -1) {
                        sweepHasCalculatedWithNegate = true;
                    }
                    int shiftAmount = shadowFrequency1 >> sweepShift1;
                    int calculatedFreq = shadowFrequency1 + (sweepDirection1 * shiftAmount);
                    
                    if (calculatedFreq > 2047) {
                        channel1On = false;
                    }
                }

                timer1 = (2048 - frequency1) * 4;
            }
            break;
        }
        // --- CANAL 2 ---
        case 0xFF16: 
            NR21 = value; 
            lengthTimer2 = 64 - (value & 0x3F);
            break;
        case 0xFF17: 
            NR22 = value;
            if ((NR22 & 0xF8) == 0) {
                channel2On = false;
            }
            break;
        case 0xFF18: 
            NR23 = value; 
            frequency2 = (frequency2 & 0x0700) | NR23;
            break;
        case 0xFF19:{
            bool wasEnabled = (NR24 & 0x40) != 0;
            bool isEnabled = (value & 0x40) != 0;
            bool trigger = (value & 0x80) != 0;

            NR24 = value; 
            frequency2 = (frequency2 & 0x00FF) | ((NR24 & 0x07) << 8);
            lengthEnabled2 = (value & 0x40) != 0;

            bool isFirstHalf = (frameSequencerStep % 2 == 0);

            if (!wasEnabled && isEnabled && !isFirstHalf) {
                if (lengthTimer2 > 0) {
                    lengthTimer2--;
                    if (lengthTimer2 == 0 && !trigger) {
                        channel2On = false;
                    }
                }
            }
            
            
            // --- TRIGGER CANAL 2 (Bit 7) ---
            if (trigger) {
                channel2On = ((NR22 & 0xF8) != 0);

                if (lengthTimer2 == 0) {
                    lengthTimer2 = 64;
                    if (isEnabled && !isFirstHalf) {
                        lengthTimer2 = 63;
                    }
                }

                currentVolume2 = (NR22 >> 4) & 0x0F; 
                volume2 = currentVolume2 / 15.0f;    

                envelopeDirection2 = (NR22 & 0x08) != 0 ? 1 : -1;
                envelopePeriod2 = NR22 & 0x07;
                envelopeTimer2 = envelopePeriod2;
                
                timer2 = (2048 - frequency2) * 4;
            }
            break;
        }
        case 0xFF1A: 
            NR30 = value;
            if ((NR30 & 0x80) == 0) channel3On = false;
            break;
        case 0xFF1B: 
            NR31 = value; 
            lengthTimer3 = 256 - value;
            break;
        case 0xFF1C: 
            NR32 = value; 
            break;
        case 0xFF1D: 
            NR33 = value; 
            frequency3 = (frequency3 & 0x0700) | NR33;
            break;
        case 0xFF1E:{
            bool wasEnabled = (NR34 & 0x40) != 0;
            bool isEnabled = (value & 0x40) != 0;
            bool trigger = (value & 0x80) != 0;

            NR34 = value; 
            frequency3 = (frequency3 & 0x00FF) | ((NR34 & 0x07) << 8);
            lengthEnabled3 = (value & 0x40) != 0;

            bool isFirstHalf = (frameSequencerStep % 2 == 0);

            if (!wasEnabled && isEnabled && !isFirstHalf) {
                if (lengthTimer3 > 0) {
                    lengthTimer3--;
                    if (lengthTimer3 == 0 && !trigger) {
                        channel3On = false;
                    }
                }
            }

            // --- TRIGGER CANAL 3 (Bit 7) ---
            if (trigger) {
                if (channel3On && timer3 <= 2) {
                    int offset = ((wavePointer + 1) / 2) & 0x0F;
                    if (offset < 4) {
                        waveRam[0] = waveRam[offset];
                    } else {
                        int base = offset & ~3;
                        for (int i = 0; i < 4; ++i) {
                            waveRam[i] = waveRam[base + i];
                        }
                    }
                }

                channel3On = ((NR30 & 0x80) != 0);

                if (lengthTimer3 == 0) {
                    lengthTimer3 = 256;
                    if (isEnabled && !isFirstHalf) {
                        lengthTimer3 = 255;
                    }
                }
                
                wavePointer = 0;

                timer3 = ((2048 - frequency3) * 2) + 6;
                waveAccessWindow = 0;
            }
            break;
        }
        // --- ESCRITURA CH4 ---
        case 0xFF20: 
            NR41 = value; 
            lengthTimer4 = 64 - (value & 0x3F);
            break;
        case 0xFF21: 
            NR42 = value;
            if ((NR42 & 0xF8) == 0) channel4On = false;
            break;
        case 0xFF22: 
            NR43 = value; 
            break;
        case 0xFF23: {
            bool wasEnabled = (NR44 & 0x40) != 0;
            bool isEnabled = (value & 0x40) != 0;
            bool trigger = (value & 0x80) != 0;

            NR44 = value; 
            lengthEnabled4 = (value & 0x40) != 0;

            bool isFirstHalf = (frameSequencerStep % 2 == 0);

            if (!wasEnabled && isEnabled && !isFirstHalf) {
                if (lengthTimer4 > 0) {
                    lengthTimer4--;
                    if (lengthTimer4 == 0 && !trigger) {
                        channel4On = false;
                    }
                }
            }
            
            
            // --- TRIGGER CANAL 4 (Bit 7) ---
            if (trigger) {
                channel4On = ((NR42 & 0xF8) != 0);

                if (lengthTimer4 == 0) {
                    lengthTimer4 = 64;
                    if (isEnabled && !isFirstHalf) {
                        lengthTimer4 = 63;
                    }
                }

                currentVolume4 = (NR42 >> 4) & 0x0F;
                volume4 = currentVolume4 / 15.0f;

                envelopeDirection4 = (NR42 & 0x08) != 0 ? 1 : -1;
                envelopePeriod4 = NR42 & 0x07;
                envelopeTimer4 = envelopePeriod4;
                
                lfsr = 0x7FFF; 

                int divisorCode = NR43 & 0x07;
                int shift = (NR43 >> 4) & 0x0F;
                int divisor = (divisorCode == 0) ? 8 : (divisorCode * 16);
                timer4 = divisor << shift;
            }
            break;
        }
        case 0xFF24: NR50 = value; break;
        case 0xFF25: NR51 = value; break;
    }
}

void APU::step(int cycles) {
    if (soundEnabled) {
        // Canal 1
        timer1 -= cycles;
        if (timer1 <= 0) {
            int reload = (2048 - frequency1) * 4;
            if (reload == 0) reload = 4;
            while (timer1 <= 0) {
                timer1 += reload;
                dutyPointer1 = (dutyPointer1 + 1) & 7;
            }
        }

        // Canal 2
        timer2 -= cycles;
        if (timer2 <= 0) {
            int reload = (2048 - frequency2) * 4;
            if (reload == 0) reload = 4;
            while (timer2 <= 0) {
                timer2 += reload;
                dutyPointer2 = (dutyPointer2 + 1) & 7;
            }
        }

        // Canal 3 (+ ventana de acceso a Wave RAM en el último T-ciclo)
        waveAccessWindow = 0;
        timer3 -= cycles;
        if (timer3 <= 0) {
            int reload = (2048 - frequency3) * 2;
            if (reload == 0) reload = 2;
            while (timer3 <= 0) {
                timer3 += reload;
                sampleBuffer = waveRam[wavePointer >> 1];
                wavePointer = (wavePointer + 1) & 31;
            }
            if (timer3 == reload) {
                waveAccessWindow = 1;
            }
        }

        // Canal 4 (LFSR)
        timer4 -= cycles;
        if (timer4 <= 0) {
            const int divisorCode = NR43 & 0x07;
            const int shift = (NR43 >> 4) & 0x0F;
            const int divisor = (divisorCode == 0) ? 8 : (divisorCode * 16);
            int reload = divisor << shift;
            if (reload <= 0) reload = 8;

            while (timer4 <= 0) {
                timer4 += reload;
                const int xorBit = (lfsr & 1) ^ ((lfsr >> 1) & 1);
                lfsr >>= 1;
                lfsr |= (xorBit << 14);

                if ((NR43 & 0x08) != 0) {
                    lfsr &= ~0x40;
                    lfsr |= (xorBit << 6);
                }
            }
        }

        // Frame Sequencer (512 Hz = cada 8192 T-ciclos)
        frameSequencerTimer -= cycles;
        if (frameSequencerTimer <= 0) [[unlikely]] {
            while (frameSequencerTimer <= 0) {
                frameSequencerTimer += 8192;
                tickFrameSequencer();
            }
        }
    }

    sampleCounter += cycles;
    if (sampleCounter >= CYCLES_PER_SAMPLE) [[unlikely]] {
        runMixer(0);
    }
}

void APU::tickFrameSequencer() {
    switch (frameSequencerStep) {
        case 0:
        case 4:
            // 256 Hz: Reloj de Longitud
            tickLength(lengthEnabled1, lengthTimer1, channel1On);
            tickLength(lengthEnabled2, lengthTimer2, channel2On);
            tickLength(lengthEnabled3, lengthTimer3, channel3On);
            tickLength(lengthEnabled4, lengthTimer4, channel4On);
            break;
        case 2:
        case 6:
            // 256 Hz: Reloj de Longitud
            tickLength(lengthEnabled1, lengthTimer1, channel1On);
            tickLength(lengthEnabled2, lengthTimer2, channel2On);
            tickLength(lengthEnabled3, lengthTimer3, channel3On);
            tickLength(lengthEnabled4, lengthTimer4, channel4On);

            // 128 Hz: Reloj de Barrido (Sweep)
            tickSweep();
            break;
        case 7:
            // 64 Hz: Reloj de Envolventes de Volumen
            tickEnvelope(envelopePeriod1, envelopeTimer1, currentVolume1, volume1, envelopeDirection1);
            tickEnvelope(envelopePeriod2, envelopeTimer2, currentVolume2, volume2, envelopeDirection2);
            tickEnvelope(envelopePeriod4, envelopeTimer4, currentVolume4, volume4, envelopeDirection4);
            break;
    }
    frameSequencerStep = (frameSequencerStep + 1) & 7;
}

void APU::runMixer(int cycles) {
    sampleCounter += cycles;

    while (sampleCounter >= CYCLES_PER_SAMPLE) {
        sampleCounter -= CYCLES_PER_SAMPLE;
        mixAudioSample();
    }
}

void APU::mixAudioSample() {
    float sample1 = 0.0f;
    float sample2 = 0.0f;
    float sample3 = 0.0f;
    float sample4 = 0.0f;

    // Muestra del Canal 1
    if (channel1On && volume1 > 0.0f) {
        int dutyIndex1 = (NR11 >> 6) & 0x03;
        sample1 = dutyCycles[dutyIndex1][dutyPointer1] * volume1;
    }

    // Muestra del Canal 2
    if (channel2On && volume2 > 0.0f) {
        int dutyIndex2 = (NR21 >> 6) & 0x03;
        sample2 = dutyCycles[dutyIndex2][dutyPointer2] * volume2;
    }

    // Muestra del Canal 3
    if (channel3On && (NR30 & 0x80)) {
        Byte waveByte = sampleBuffer;

        int nibble = (wavePointer % 2 == 0) ? (waveByte >> 4) : (waveByte & 0x0F);
        int volumeCode = (NR32 >> 5) & 0x03;
        int shiftedNibble = 0;

        switch (volumeCode) {
            case 0: shiftedNibble = 0; break;
            case 1: shiftedNibble = nibble; break;
            case 2: shiftedNibble = nibble >> 1; break;
            case 3: shiftedNibble = nibble >> 2; break;
        }

        sample3 = (shiftedNibble / 7.5f) - 1.0f;
    }

    // Muestra del Canal 4
    if (channel4On && volume4 > 0.0f) {
        sample4 = ((lfsr & 1) == 0 ? 1.0f : -1.0f) * volume4;
    }

    // ==========================================
    // 2.1 DISTRIBUCIÓN ESTÉREO (PANNING - NR51)
    // ==========================================
    float leftMix = 0.0f;
    float rightMix = 0.0f;

    if (NR51 & 0x10) leftMix += sample1;
    if (NR51 & 0x01) rightMix += sample1;
    if (NR51 & 0x20) leftMix += sample2;
    if (NR51 & 0x02) rightMix += sample2;
    if (NR51 & 0x40) leftMix += sample3;
    if (NR51 & 0x04) rightMix += sample3;
    if (NR51 & 0x80) leftMix += sample4;
    if (NR51 & 0x08) rightMix += sample4;

    // ==========================================
    // 2.2 VOLUMEN MAESTRO (FADE-OUT - NR50)
    // ==========================================
    float masterLeftVol = ((NR50 >> 4) & 0x07) / 7.0f;
    float masterRightVol = (NR50 & 0x07) / 7.0f;

    float finalLeft = leftMix * masterLeftVol * 0.1f;
    float finalRight = rightMix * masterRightVol * 0.1f;

    // Si el ring buffer está lleno (ej. durante tests), descartamos el bloque más antiguo en O(1)
    if (availableSamples + 2 > MAX_AUDIO_BUFFER_SAMPLES) {
        constexpr size_t DROP_SAMPLES = 1024;
        const size_t dropCount = std::min(availableSamples, DROP_SAMPLES);
        readPos = (readPos + dropCount) & AUDIO_BUFFER_MASK;
        availableSamples -= dropCount;
    }

    audioBuffer[writePos] = finalLeft;
    writePos = (writePos + 1) & AUDIO_BUFFER_MASK;
    audioBuffer[writePos] = finalRight;
    writePos = (writePos + 1) & AUDIO_BUFFER_MASK;
    availableSamples += 2;
}

size_t APU::readAudioSamples(float* destination, size_t count) {
    if (!destination || count == 0 || availableSamples == 0) {
        return 0;
    }

    const size_t samplesToRead = std::min(count, availableSamples);
    const size_t firstChunk = std::min(samplesToRead, MAX_AUDIO_BUFFER_SAMPLES - readPos);
    std::copy_n(&audioBuffer[readPos], firstChunk, destination);

    const size_t secondChunk = samplesToRead - firstChunk;
    if (secondChunk > 0) {
        std::copy_n(&audioBuffer[0], secondChunk, destination + firstChunk);
    }

    readPos = (readPos + samplesToRead) & AUDIO_BUFFER_MASK;
    availableSamples -= samplesToRead;
    return samplesToRead;
}

size_t APU::getAvailableAudioSamples() const {
    return availableSamples;
}

void APU::clearAudioBuffer() {
    readPos = 0;
    writePos = 0;
    availableSamples = 0;
}

