// SPDX-License-Identifier: GPL-3.0-only
const $ = id => document.getElementById(id);
const canvas = document.querySelector('canvas').getContext('2d');
const image = canvas.createImageData(240,240);
const status = $('status'), start = $('start');
const dials = [], switches = [], keys = [];
const storage = 'lattice.patch.1';
const held = new Map();
let audio, processor, gain, volume = 55, active = false;

function frame({data}) {
  if (data.patch) {
    try { localStorage.setItem(storage, JSON.stringify([...data.patch])); }
    catch { status.textContent = 'Browser storage unavailable. Patch kept only for this session.'; }
    return;
  }
  const {lcd, lights, steps} = data;
  for (let i=0, j=0; i<lcd.length; i+=2, j+=4) {
    const c = lcd[i]*256 + lcd[i+1];
    image.data[j] = (c>>11)*255/31;
    image.data[j+1] = ((c>>5)&63)*255/63;
    image.data[j+2] = (c&31)*255/31;
    image.data[j+3] = 255;
  }
  canvas.putImageData(image,0,0);
  switches.forEach((b,i) => b.classList.toggle('lit', Boolean(lights & (1<<i))));
  keys.forEach((b,i) => b.classList.toggle('pattern', steps >= 0 && Boolean(steps & (1<<i))));
  data.dials.forEach((v,i) => rotate(dials[i],v));
}

function send(type, id, amount) {
  if (processor) processor.port.postMessage([type,id,amount]);
  else status.textContent = 'Press Start sound to play.';
}
function releaseAll() {
  for (const release of held.values()) release();
  held.clear();
}
window.addEventListener('blur',releaseAll);
start.onclick = async () => {
  start.disabled = true;
  try {
    if (!processor) {
      audio = new AudioContext({sampleRate:44100});
      if (audio.sampleRate !== 44100 || !audio.audioWorklet) throw Error('AudioWorklet unavailable');
      await audio.resume();
      const [module] = await Promise.all([
        fetch('lattice.wasm').then(r=>r.arrayBuffer()).then(buf=>WebAssembly.compile(buf)),
        audio.audioWorklet.addModule('voice.js')
      ]);
      let patch;
      try { patch = JSON.parse(localStorage.getItem(storage)); } catch {}
      processor = new AudioWorkletNode(audio,'lattice',{
        numberOfInputs:0, numberOfOutputs:1, outputChannelCount:[2],
        processorOptions:{module,patch}
      });
      processor.port.onmessage = frame;
      processor.onprocessorerror = () => { status.textContent = 'Audio stopped. Reload this page to restart.'; };
      gain = audio.createGain();
      gain.gain.value = volume/100;
      processor.connect(gain).connect(audio.destination);
    } else if (active && audio.state === 'running') {
      releaseAll();
      await audio.suspend();
    } else await audio.resume();
    active = audio.state === 'running';
    start.textContent = active ? 'Ⅱ Pause sound' : '▶ Resume sound';
    status.textContent = active ? 'Live · 44.1 kHz stereo' : 'Audio paused';
  } catch (e) {
    console.error(e);
    if (audio) await audio.close();
    processor = null;
    status.textContent = 'Audio unavailable. Open in a recent browser or listen to MATRIX below.';
  } finally { start.disabled = false; }
};

function press(b, token, type, id) {
  if (held.has(token)) return;
  b.classList.add('pressed');
  send(type,id,type === 2 ? 99 : 1);
  held.set(token, () => {
    b.classList.remove('pressed');
    send(type,id,0);
  });
}
function lift(token) {
  held.get(token)?.();
  held.delete(token);
}
function pad(parent, text, type, id) {
  const b = document.createElement('button');
  b.textContent = text;
  b.onpointerdown = e => {
    if (e.button !== 0) return;
    b.setPointerCapture(e.pointerId);
    press(b,e.pointerId,type,id);
  };
  b.onlostpointercapture = e => lift(e.pointerId);
  b.onpointerup = b.onpointercancel = e => lift(e.pointerId);
  b.onkeydown = e => {
    if (e.key === ' ' || e.key === 'Enter') { e.preventDefault(); press(b,b,type,id); }
  };
  b.onkeyup = e => { if (e.key === ' ' || e.key === 'Enter') lift(b); };
  b.onblur = () => lift(b);
  parent.append(b);
  return b;
}
function rotate(b,v) {
  b.style.setProperty('--angle',`${(v-50)*2.65}deg`);
  b.setAttribute('aria-valuenow',v);
}
function dial(id,label) {
  const b = document.createElement('button');
  b.className = 'dial';
  b.innerHTML = `<span>${label}</span><i></i>`;
  b.title = `${label} · drag vertically, scroll or press arrow keys`;
  b.setAttribute('role','slider');
  b.setAttribute('aria-label',label);
  b.setAttribute('aria-valuemin','0');
  b.setAttribute('aria-valuemax','100');
  const change = n => {
    if (id !== -1) return send(1,id,n);
    volume = Math.min(100,Math.max(0,volume+n*2));
    rotate(b,volume);
    if (gain) gain.gain.setTargetAtTime(volume/100,audio.currentTime,0.01);
  };
  b.onwheel = e => { e.preventDefault(); change(-Math.sign(e.deltaY)); };
  b.onkeydown = e => {
    if (!e.key.startsWith('Arrow')) return;
    e.preventDefault();
    change(['ArrowRight','ArrowUp'].includes(e.key) ? 1 : -1);
  };
  let y, dragged;
  b.onpointerdown = e => {
    b.setPointerCapture(e.pointerId);
    y = e.clientY;
    dragged = false;
  };
  b.onpointermove = e => {
    if (!b.hasPointerCapture(e.pointerId)) return;
    const step = id===1 || id===6 ? 14 : 4;
    const amount = Math.trunc((y-e.clientY)/step);
    if (amount) { dragged=true; change(amount); y -= amount*step; }
  };
  b.onpointerup = e => {
    const bounds = b.getBoundingClientRect();
    if (!dragged) change(e.clientX-bounds.left < bounds.width/2 ? -1 : 1);
  };
  if (id >= 0) dials[id] = b;
  rotate(b,id < 0 ? volume : [48,20,86,62,54,46,0][id]);
  $(id>=2 && id<=5 ? 'params' : 'global').append(b);
}

dial(-1,'MASTER');
dial(0,'SELECT');
dial(6,'PRESETS');
dial(1,'ALGORITHM');
['SUB','DATA','AIR','SPACE'].forEach((label,i)=>dial(i+2,label));
['OCT−','OCT+','FX','SCL','ENV','LFO','EDIT','GLO','HOME','SAVE','ARP','SEQ','PLAY','REC']
  .forEach((text,id) => switches.push(pad($(id<2?'octaves':'switches'),text,0,id)));
const names = 'C C♯ D D♯ E F F♯ G G♯ A A♯ B'.split(' ');
let white = 0;
for (let k=0;k<27;k++) {
  const b = pad($('keys'),'',2,k);
  const note = 53+k, name = names[note%12];
  b.setAttribute('aria-label', name + (Math.floor(note/12)-1));
  if (name.length > 1) {
    b.className = 'black';
    b.style.left = `${white*100/16}%`;
  } else white++;
  keys.push(b);
}
const map = 'awsedftgyhujkolp;';
window.addEventListener('keydown',e => {
  if (e.ctrlKey || e.metaKey || e.altKey || e.repeat) return;
  const i = map.indexOf(e.key.toLowerCase());
  if (i>=0) press(keys[i+7],e.code,2,i+7);
  if (e.key === 'Shift') press(switches[7],e.code,0,7);
});
window.addEventListener('keyup', e => lift(e.code));
