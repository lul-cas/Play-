#include "SH_AudioWorklet.h"
#include <atomic>
#include <algorithm>
#include <cstring>
#include <emscripten.h>

enum
{
	CHANNEL_COUNT = 2,
	RING_FRAMES = 0x4000,
	TARGET_FRAMES = 2646,
	SAMPLE_RATE = 44100,
};

struct AUDIO_RING
{
	std::atomic<uint32> writePosition;
	std::atomic<uint32> readPosition;
	std::atomic<uint32> underrunCount;
	std::atomic<uint32> droppedFrameCount;
	int16 samples[RING_FRAMES * CHANNEL_COUNT];
};

static AUDIO_RING g_ring;

EM_JS(void, startAudioWorklet, (AUDIO_RING * ring, int ringFrames, int targetFrames, int rate), {
	const registerOutput = () => {
		registerProcessor("ps2-output", class extends AudioWorkletProcessor {
			constructor({ processorOptions: { buffer, ring, ringFrames, targetFrames } }) {
				super();
				this.state = new Uint32Array(buffer, ring, 4);
				this.samples = new Int16Array(buffer, ring + 16, ringFrames * 2);
				this.mask = ringFrames - 1;
				this.target = targetFrames;
				this.average = targetFrames;
				this.fraction = 0;
				this.gain = 0;
				this.playing = false;
				this.last = [0, 0];
			}
			process(inputs, outputs) {
				const output = outputs[0];
				const frames = output[0].length;
				const { state, samples, mask, target } = this;
				const write = Atomics.load(state, 0);
				let read = Atomics.load(state, 1);
				let available = (write - read) >>> 0;
				if (available > target * 3) {
					read = (write - target) >>> 0;
					available = target;
					this.average = target;
					this.gain = 0;
				}
				if (!this.playing && available >= target) {
					this.playing = true;
					this.average = available;
				}
				this.average += (available - this.average) * 0.01;
				const drift = Math.max(-0.01, Math.min(0.01, (this.average - target) / target * 0.02));
				const shortage = Math.max(0, 1 - available / (target * 0.5));
				const step = 1 + drift - shortage * 0.3;
				for (let i = 0; i < frames; i++) {
					if (this.playing && available < 4) {
						this.playing = false;
						Atomics.add(state, 2, 1);
					}
					this.gain = Math.max(0, Math.min(1, this.gain + (this.playing ? 0.004 : -0.004)));
					for (let channel = 0; channel < 2; channel++) {
						if (this.playing) {
							const t = this.fraction;
							const a = samples[((read & mask) << 1) + channel];
							const b = samples[(((read + 1) & mask) << 1) + channel];
							const c = samples[(((read + 2) & mask) << 1) + channel];
							const d = samples[(((read + 3) & mask) << 1) + channel];
							this.last[channel] = (b + 0.5 * t * (c - a + t * (2 * a - 5 * b + 4 * c - d + t * (3 * (b - c) + d - a)))) / 32768;
						}
						output[channel][i] = this.last[channel] * this.gain;
					}
					if (this.playing) {
						this.fraction += step;
						const advance = Math.floor(this.fraction);
						this.fraction -= advance;
						read = (read + advance) >>> 0;
						available -= advance;
					}
				}
				Atomics.store(state, 1, read);
				return true;
			}
		});
	};
	const context = new AudioContext({ sampleRate: rate, latencyHint: "interactive" });
	const resume = () => context.resume();
	for (const name of ["pointerdown", "pointerup", "keydown", "change"]) document.addEventListener(name, resume, { passive: true });
	const source = URL.createObjectURL(new Blob(["(" + registerOutput + ")()"], { type: "text/javascript" }));
	context.audioWorklet.addModule(source).then(() => {
		const node = new AudioWorkletNode(context, "ps2-output", {
			numberOfInputs: 0,
			outputChannelCount: [2],
			processorOptions: { buffer: wasmMemory.buffer, ring, ringFrames, targetFrames }
		});
		node.connect(context.destination);
		Module["audioNode"] = node;
	});
});

void CSH_AudioWorklet::Start()
{
	startAudioWorklet(&g_ring, RING_FRAMES, TARGET_FRAMES, SAMPLE_RATE);
}

CSoundHandler::FactoryFunction CSH_AudioWorklet::GetFactoryFunction()
{
	return []() { return new CSH_AudioWorklet(); };
}

CSH_AudioWorklet::STATS CSH_AudioWorklet::GetStats()
{
	return {g_ring.underrunCount, g_ring.droppedFrameCount, g_ring.writePosition - g_ring.readPosition};
}

void CSH_AudioWorklet::Reset()
{
}

void CSH_AudioWorklet::Write(int16* samples, unsigned int sampleCount, unsigned int sampleRate)
{
	uint32 frameCount = sampleCount / CHANNEL_COUNT;
	uint32 writePosition = g_ring.writePosition;
	uint32 freeFrames = RING_FRAMES - (writePosition - g_ring.readPosition);
	if(frameCount > freeFrames)
	{
		g_ring.droppedFrameCount += frameCount;
		return;
	}
	uint32 offset = writePosition & (RING_FRAMES - 1);
	uint32 firstFrameCount = std::min<uint32>(frameCount, RING_FRAMES - offset);
	memcpy(g_ring.samples + offset * CHANNEL_COUNT, samples, firstFrameCount * CHANNEL_COUNT * sizeof(int16));
	memcpy(g_ring.samples, samples + firstFrameCount * CHANNEL_COUNT, (frameCount - firstFrameCount) * CHANNEL_COUNT * sizeof(int16));
	g_ring.writePosition = writePosition + frameCount;
}

bool CSH_AudioWorklet::HasFreeBuffers()
{
	return true;
}

void CSH_AudioWorklet::RecycleBuffers()
{
}
