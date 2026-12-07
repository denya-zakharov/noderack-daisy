// AudioWorklet: runs the same C++ core (nr_core.wasm) that the Daisy firmware runs.
class NrProcessor extends AudioWorkletProcessor {
  constructor(opts) {
    super();
    const mod = new WebAssembly.Module(opts.processorOptions.wasm);
    this.ex = new WebAssembly.Instance(mod, {}).exports;
    this.ex._initialize();
    this.ex.nr_init(sampleRate);
    this.port.onmessage = (e) => {
      const { id, v, norm } = e.data;
      norm ? this.ex.nr_set_norm(id, v) : this.ex.nr_set(id, v);
    };
  }
  process(_in, outputs) {
    const out = outputs[0], n = out[0].length;
    const ptr = this.ex.nr_process(n);
    const src = new Float32Array(this.ex.memory.buffer, ptr, n);
    for (const ch of out) ch.set(src);
    return true;
  }
}
registerProcessor('nr-core', NrProcessor);
