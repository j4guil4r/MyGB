interface MyGBModule {
    HEAPU8: Uint8Array;
    HEAPU32: Uint32Array;
    HEAPF32: Float32Array;
    _malloc(size: number): number;
    _free(ptr: number):void;
    _gb_init(): void;
    _gb_load_rom(ptr: number, size: number): boolean;
    _gb_step_frame(): void;
    _gb_get_framebuffer(): number;
    _gb_set_button(button: number, pressed: boolean): void;
    _gb_get_audio_samples(outBuffer: number, maxSamples: number): number;
}

declare global {
    function createMyGBModule(): Promise<MyGBModule>;
}

const GB_WIDTH = 160;
const GB_HEIGHT = 144;
const PIXEL_COUNT = GB_WIDTH * GB_HEIGHT;
const FRAME_TIME_MS = 1000/59.7275;

const SAMPLE_RATE = 44100;
const MAX_AUDIO_SAMPLES = 16384;

const KEY_MAP: Record<string, number> = {
    ArrowRight: 0,
    ArrowLeft: 1,
    ArrowUp: 2,
    ArrowDown: 3,
    KeyZ: 4,
    KeyX: 5,
    KeyA: 6,
    KeyS: 7,
}

async function main(){
    const gb = await createMyGBModule();
    gb._gb_init();

    const canvas = document.getElementById("screen") as HTMLCanvasElement;
    const ctx = canvas.getContext("2d");
    if(!ctx)
	throw new Error("fallo ctx 2d");
    const imgData = ctx.createImageData(GB_WIDTH, GB_HEIGHT);
    const pixels = imgData.data;

    const audioPtr = gb._malloc(MAX_AUDIO_SAMPLES * Float32Array.BYTES_PER_ELEMENT);
    let audioCtx: AudioContext | null = null;
    let nextAudioTime = 0;

    let romLoaded = false;
    let lastTime = performance.now();
    let accumulator = 0;

    const ensureAudio = () => {
	if(!audioCtx) {
	    audioCtx = new AudioContext({sampleRate: SAMPLE_RATE})
	    nextAudioTime = audioCtx.currentTime;
	}
	if(audioCtx.state == "suspended") {
	    void audioCtx.resume();
	}
    }

    const flushAudio = () => {
	const sampleCount = gb._gb_get_audio_samples(audioPtr, MAX_AUDIO_SAMPLES);
	if (sampleCount <= 0 || !audioCtx || audioCtx.state !== "running") return;

	const frames = sampleCount >>> 1;

	if (frames === 0) return;

	const now = audioCtx.currentTime;
	if (nextAudioTime < now) {
	    nextAudioTime = now + 0.05;
	}
	if (nextAudioTime > now + 0.2) {
	    return;
	}

	const buffer = audioCtx.createBuffer(2, frames, SAMPLE_RATE);
	const left = buffer.getChannelData(0);
	const right = buffer.getChannelData(1);

	const audioIndex = audioPtr >>> 2;
	const heap = gb.HEAPF32;

	for (let i = 0; i < frames; i++) {
	    left[i] = heap[audioIndex + i * 2] ?? 0;
	    right[i] = heap[audioIndex + i * 2 + 1] ?? 0;
	}

	const source = audioCtx.createBufferSource();
	source.buffer = buffer;
	source.connect(audioCtx.destination);
	source.start(nextAudioTime);

	nextAudioTime += buffer.duration;
    };

    const renderFramebuffer = () => {
	const fbIdx = gb._gb_get_framebuffer() >>> 2;

	for(let i = 0; i < PIXEL_COUNT; i++){
	    const argb = gb.HEAPU32[fbIdx + i] ?? 0;
	    const dst = i*4;

	    pixels[dst] = (argb >> 16) & 0xff;
	    pixels[dst+1] = (argb >> 8) & 0xff;
	    pixels[dst+2] = argb & 0xff;
	    pixels[dst+3] = 255;
	}
	ctx.putImageData(imgData,0,0);
    };

    const loop = (now: number) => {
	const delta = Math.min(now - lastTime, 100);
	lastTime = now;

	if(romLoaded) {
	    accumulator += delta;
	    let stepped = false;
	    while(accumulator >= FRAME_TIME_MS) {
		gb._gb_step_frame();
		accumulator -= FRAME_TIME_MS;
		stepped = true;
	    }

	    if(stepped) {
		renderFramebuffer();
		flushAudio();
	    }
	}
	requestAnimationFrame(loop);
    };

    const romInput = document.getElementById("rom-input") as HTMLInputElement;
    const romName = document.getElementById("rom-name");

    romInput.addEventListener("change", async () => {
	const file = romInput.files?.[0];
	if (!file) return;

	ensureAudio();

	const bytes = new Uint8Array(await file.arrayBuffer());

	const ptr = gb._malloc(bytes.length);
	gb.HEAPU8.set(bytes, ptr);
	const ok = gb._gb_load_rom(ptr, bytes.length);
	gb._free(ptr);


	if(ok) {
	    romLoaded = true;
	    accumulator = 0;
	    lastTime = performance.now();
	    nextAudioTime = 0;
	    if (romName) romName.textContent = file.name;
	}
    });
    requestAnimationFrame(loop);

    
    window.addEventListener("keydown", (event) => {
	const button = KEY_MAP[event.code];
	if(button == undefined) return;

	event.preventDefault();
	ensureAudio();
	if(!event.repeat && romLoaded) gb._gb_set_button(button, true);
    });


    window.addEventListener("keyup", (event) => {
	const button = KEY_MAP[event.code];
	if(button == undefined) return;

	event.preventDefault();
	if(romLoaded) gb._gb_set_button(button, false);
    });
}

main();
export {};

