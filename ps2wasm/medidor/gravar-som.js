(async () => {
  const node = window.soundOutput;
  const context = node.context;
  await context.resume();
  const source = `registerProcessor("gravador", class extends AudioWorkletProcessor {
    process([input]) {
      const frames = new Int16Array(256);
      if (input.length) for (let i = 0; i < 128; i++) for (let c = 0; c < 2; c++) frames[i * 2 + c] = Math.max(-32768, Math.min(32767, (input[c] ?? input[0])[i] * 32768));
      this.port.postMessage(frames, [frames.buffer]);
      return true;
    }
  });`;
  await context.audioWorklet.addModule(URL.createObjectURL(new Blob([source], { type: "text/javascript" })));
  const recorder = new AudioWorkletNode(context, "gravador");
  const blocks = [];
  recorder.port.onmessage = (e) => blocks.push(e.data);
  node.connect(recorder);
  window.soundInfo = () => ({ rate: context.sampleRate, total: blocks.length * 128 });
  window.soundPart = (at, count) => {
    const first = at / 128 | 0, last = Math.min(blocks.length, first + Math.ceil(count / 128));
    const bytes = new Uint8Array((last - first) * 512);
    for (let i = first; i < last; i++) bytes.set(new Uint8Array(blocks[i].buffer), (i - first) * 512);
    let s = "";
    for (let i = 0; i < bytes.length; i += 32768) s += String.fromCharCode(...bytes.subarray(i, i + 32768));
    return btoa(s);
  };
  window.soundLevels = [];
  if (!M.getAudioStats) return;
  let lowest = Infinity, before = M.getAudioStats().underruns;
  setInterval(() => { lowest = Math.min(lowest, M.getAudioStats().bufferedFrames); }, 4);
  setInterval(() => {
    const now = M.getAudioStats().underruns;
    window.soundLevels.push([Math.round(lowest / 44.1), now - before]);
    before = now;
    lowest = Infinity;
  }, 1000);
})()
