(() => {
  const source = document.getElementById("outputCanvas");
  const map = document.createElement("canvas");
  map.width = map.height = 120;
  const context = map.getContext("2d", { willReadFrequently: true });
  const center = { x: 60, y: 60 };
  const held = new Set();
  const set = (code, down) => {
    if (held.has(code) === down) return;
    down ? held.add(code) : held.delete(code);
    source.dispatchEvent(new KeyboardEvent(down ? "keydown" : "keyup", { code, key: code, bubbles: true }));
  };
  const state = { change: 0, angle: null, recoveries: 0, racing: false };
  window.piloto = state;
  const read = () => {
    const sx = source.width / 640, sy = source.height / 480;
    context.drawImage(source, 38 * sx, 313 * sy, 120 * sx, 120 * sy, 0, 0, 120, 120);
    const { data } = context.getImageData(0, 0, 120, 120);
    const route = new Uint8Array(120 * 120);
    for (let i = 0; i < route.length; i++) route[i] = Math.min(data[i * 4], data[i * 4 + 1], data[i * 4 + 2]) > 175 ? 1 : 0;
    let orange = 0;
    for (let y = 54; y < 67; y++) for (let x = 54; x < 67; x++) {
      const i = (y * 120 + x) * 4;
      if (data[i] > 200 && data[i + 1] > 120 && data[i + 1] < 210 && data[i + 2] < 150) orange++;
    }
    state.racing = orange >= 8;
    return route;
  };
  const inside = (x, y) => Math.hypot(x - center.x, y - center.y) < 58;
  const heading = (route) => {
    let best = null;
    for (const radius of [14, 18, 22]) {
      for (let a = -110; a <= 110; a += 4) {
        const x = Math.round(center.x + radius * Math.sin(a * Math.PI / 180));
        const y = Math.round(center.y - radius * Math.cos(a * Math.PI / 180));
        if (route[y * 120 + x] && (best === null || Math.abs(a) < Math.abs(best))) best = a;
      }
      if (best !== null) return best;
    }
    return null;
  };
  const difference = (a, b) => {
    let n = 0;
    for (let y = 0; y < 120; y++) for (let x = 0; x < 120; x++) if (inside(x, y) && a[y * 120 + x] !== b[y * 120 + x]) n++;
    return n;
  };
  let previous = read(), still = 0, recovery = 0, tick = 0;
  const timer = setInterval(() => {
    const route = read();
    if (++tick % 10 === 0) {
      state.change = difference(route, previous);
      previous = route;
      still = state.racing && recovery === 0 && state.change < 12 ? still + 1 : 0;
      if (still >= 3) { recovery = 35; still = 0; state.recoveries++; }
    }
    const angle = state.angle = heading(route);
    if (!state.racing) {
      recovery = 0;
      set("KeyA", false);
      set("ArrowLeft", false);
      set("ArrowRight", false);
      set("KeyZ", tick % 40 < 3);
      return;
    }
    if (recovery > 0) {
      recovery--;
      set("KeyZ", false);
      set("KeyA", recovery > 4);
      set("ArrowLeft", (angle ?? 0) > 0);
      set("ArrowRight", (angle ?? 0) <= 0);
      return;
    }
    set("KeyA", false);
    set("KeyZ", angle === null || Math.abs(angle) < 50 || tick % 3 === 0);
    set("ArrowLeft", angle !== null && angle < -9);
    set("ArrowRight", angle !== null && angle > 9);
  }, 100);
  state.stop = () => { clearInterval(timer); for (const code of [...held]) set(code, false); };
  state.keys = () => [...held].join("+");
})();
