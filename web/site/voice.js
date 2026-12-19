// SPDX-License-Identifier: GPL-3.0-only
class Lattice extends AudioWorkletProcessor {
  constructor({processorOptions: {module, patch}}) {
    super();
    const x = this.x = new WebAssembly.Instance(module).exports;
    const bytes = this.patch = new Uint8Array(x.memory.buffer, x.patch_data(), x.patch_size());
    if (patch?.length === bytes.length) bytes.set(patch);
    x.start();
    this.samples = new Int32Array(x.memory.buffer, x.process(0), 256);
    this.screen = new Uint8Array(x.memory.buffer, x.display(), 240*240*2);
    this.port.onmessage = ({data}) => {
      x.input(...data);
      if (x.take_save()) this.port.postMessage({patch: bytes.slice()});
    };
    this.until = 0;
  }
  process(inputs, [out]) {
    const {x, samples} = this;
    for (let k = 0; k < out[0].length; k += 128) {
      const count = Math.min(128, out[0].length - k);
      x.process(count);
      for (let i = 0; i < count; i++) {
        out[0][i+k] = samples[2*i] / 32768;
        out[1][i+k] = samples[2*i+1] / 32768;
      }
    }
    this.until -= out[0].length;
    if (this.until <= 0) {
      this.until += 2940;
      x.display();
      const lcd = this.screen.slice();
      const dials = Array.from({length:7}, (_,i) => x.dial(i));
      this.port.postMessage({lcd, dials, lights:x.indicators(), steps:x.steps()}, [lcd.buffer]);
    }
    return true;
  }
}
registerProcessor('lattice', Lattice);
