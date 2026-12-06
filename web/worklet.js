// Leeloo audio worklet: the Elements DSP (WebAssembly) at the device's sample rate.
const K = { contour:0, bow:1, blow:2, strike:3, coarse:4, fine:5, fmAmt:6, flow:7, mallet:8,
  bowTimbre:9, blowTimbre:10, strikeTimbre:11, geometry:12, brightness:13, damping:14, position:15, space:16,
  model:17, easter:18, fm:19, noteMode:20 };
// Trimmer order on the panel (left to right) and the parameter each one wobbles.
const TRIM_TARGET = [K.bowTimbre, K.flow, K.blowTimbre, K.mallet, K.strikeTimbre,
                     K.damping, K.geometry, K.position, K.brightness, K.space];
class LeelooProcessor extends AudioWorkletProcessor {
  constructor(options) {
    super();
    const wasi = new Proxy({}, { get: () => () => 0 });
    const mod = new WebAssembly.Module(options.processorOptions.wasm);
    this.e = new WebAssembly.Instance(mod, { wasi_snapshot_preview1: wasi }).exports;
    if (this.e._initialize) this.e._initialize();
    this.e.ll_init(sampleRate);
    this.base = new Float32Array(17);
    this.trim = new Float32Array(10); this.fmDepth = 0;
    this.hz = 0.25; this.ph = 0; this.bend = 0;
    this.outL = true; this.outR = true; this.vol = 0.8; this.gain = 1; this.route = 2; // 1 blow, 2 strike, 3 both
    this.blocks = 0;
    this.port.onmessage = (ev) => {
      const m = ev.data, e = this.e;
      if (m.t === 'k') this.base.set(m.base);
      else if (m.t === 'trim') { this.trim.set(m.d); this.fmDepth = m.fm; }
      else if (m.t === 'lfo') this.hz = m.hz;
      else if (m.t === 'p') e.ll_set(m.id, m.v);
      else if (m.t === 'note') e.ll_note_on(m.n, m.vel);
      else if (m.t === 'gate') e.ll_gate(m.on ? 1 : 0);
      else if (m.t === 'bend') this.bend = m.v;
      else if (m.t === 'out') { this.outL = m.l; this.outR = m.r; this.vol = m.vol; this.gain = m.gain; this.route = m.route; }
    };
  }
  process(inputs, outputs) {
    const e = this.e, out = outputs[0], n = out[0].length;
    this.ph += n / sampleRate * this.hz; if (this.ph > 1) this.ph -= 1;
    const lfo = Math.sin(this.ph * 2 * Math.PI);
    const v = this.base.slice();
    for (let i = 0; i < 10; i++) {
      const p = TRIM_TARGET[i];
      v[p] = Math.min(1, Math.max(0, v[p] + this.trim[i] * lfo * 0.5));
    }
    for (let p = 0; p < 17; p++) if (p !== K.fmAmt) e.ll_set(p, v[p]);
    e.ll_set(K.fm, this.fmDepth * lfo * 12 + this.bend);
    const mem = new Float32Array(e.memory.buffer);
    const ia = e.ll_in_a() >> 2, ib = e.ll_in_b() >> 2, lp = e.ll_out_l() >> 2, rp = e.ll_out_r() >> 2;
    const inp = inputs[0] && inputs[0][0];
    for (let i = 0; i < n; i++) {
      const x = inp ? inp[i] * this.gain : 0;
      mem[ia + i] = this.route & 1 ? x : 0;
      mem[ib + i] = this.route & 2 ? x : 0;
    }
    e.ll_process(n);
    const L = out[0], R = out[1] || out[0], g = this.vol;
    for (let i = 0; i < n; i++) {
      const a = mem[lp + i], b = mem[rp + i];
      if (this.outL && this.outR) { L[i] = a * g; R[i] = b * g; }
      else if (this.outL || this.outR) { const s = (a + b) * 0.5 * g; L[i] = s; R[i] = s; }
      else { L[i] = 0; R[i] = 0; }
    }
    if ((++this.blocks & 7) === 0)
      this.port.postMessage({ lfo, ex: e.ll_exciter_level(), res: e.ll_resonator_level() });
    return true;
  }
}
registerProcessor('leeloo', LeelooProcessor);
