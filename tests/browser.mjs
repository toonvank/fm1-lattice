// SPDX-License-Identifier: GPL-3.0-only
// Run after web/build.py. Compare the WebAssembly output with native C and
// exercise the installer against an in-memory Web MIDI keyboard and loader.
import assert from 'node:assert/strict';
import {execFileSync} from 'node:child_process';
import {readFileSync} from 'node:fs';
import {checkPackage} from '../out/site/install/package.js';
import {Updater, pack7, unpack7} from '../out/site/install/fm1ota.js';

const file = name => readFileSync('out/site/' + name);
const {instance:{exports:x}} = await WebAssembly.instantiate(file('lattice.wasm'));
x.start();
execFileSync('cc',['-std=c11','-O2','-ffp-contract=off','tests/render.c','-o','out/web-reference']);
const ref = execFileSync('out/web-reference',['matrix','4']);
const pcm = new Int16Array(ref.length/2);
for (let offset=0;offset<pcm.length;offset+=256) {
  const n = Math.min(256, pcm.length-offset);
  pcm.set(new Int32Array(x.memory.buffer, x.process(n/2), n),offset);
}
assert.deepEqual(Buffer.from(pcm.buffer),ref);
x.input(0,11,1); // SEQ
x.process(128);
const prev=x.steps();
x.input(2,3,101);
x.process(128); // the audio interrupt picks up edits at the block boundary
assert.equal(x.steps(),prev^8);
x.input(0,9,1);
assert.equal(x.take_save(),1);
console.log('PASS  WebAssembly matches 176,400 native stereo frames, step editing and SAVE');

const raw = new Uint8Array(file('lattice.fwsc'));
const entry = JSON.parse(file('release.json'));
const pkg = await checkPackage(raw,entry);
raw[15000] ^= 1;
await assert.rejects(checkPackage(raw,entry),/SHA-256 differs/);
await assert.rejects(checkPackage(raw,{...entry,sha256:null}),/CRC/);
console.log('PASS  published package, checksum rejection and file integrity');

function frame(cmd, payload) {
  const checksum= ~payload.reduce((a,b)=>a+b,0)&255;
  return [240,...pack7([0,89,cmd,payload.length,0,0,...payload,checksum]),247];
}
function simulate(identity, refuse=false) {
  const input={name:'FM-1'};
  const log=[];
  let writing=false;
  const answer = data => input.onmidimessage({data});
  const request = (addr,len) => answer(frame(48,[0,addr&255,addr>>>8&255,
    addr>>>16&255,addr>>>24,len&255,len>>>8,0]));
  const output={name:'FM-1',send(bytes) {
    if (bytes.length===10 && bytes[1]===0 && bytes[2]===50) {
      answer(frame(17,[...new TextEncoder().encode(identity.padEnd(27,'\0'))]));
    } else if (bytes[1]===34) {
      log.push(identity);
      writing=identity.startsWith('ota-');
      request(refuse ? 0xf2000000 : 128, 512);
    } else {
      const b=unpack7(bytes.slice(1,-1));
      if (b[10]===0) {
        assert.deepEqual(b.slice(14,-1),[...pkg.image.slice(128,640)]);
        request(writing ? 0xf0000000 : 0xe0000000,8);
      } else if (b[10]!==0xf2) identity=writing ? pkg.product : 'ota-FM-1_900';
    }
  }};
  return {up:new Updater({inputs:[input],outputs:[output]}),log};
}
const go = async (target) => {
  const device=await target.up.find();
  assert.equal(target.log.length,0); // Connect is identification only
  return target.up.install(pkg.image,pkg.product,null,device);
};
const wrong=simulate('SMK-37 Pro_016');
await assert.rejects(go(wrong),e=>e.code==='model');
assert.equal(wrong.log.length,0);
const foreign=simulate('ota-FM-1_016');
await assert.rejects(foreign.up.resume(pkg.image,null,pkg.product),e=>e.code==='model');
assert.equal(foreign.log.length,0);
const normal=simulate('FM-1_016'), recovery=simulate('ota-FM-1_900'), overlap=simulate('FM-1_69433',true);
await Promise.all([
  go(normal).then(id=>assert.equal(id,pkg.product)),
  recovery.up.resume(pkg.image,null,pkg.product).then(ok=>assert.ok(ok)),
  assert.rejects(go(overlap),e=>e.code==='addons'),
]);
assert.deepEqual(normal.log,['FM-1_016','ota-FM-1_900']);
assert.deepEqual(recovery.log,['ota-FM-1_900']);
assert.deepEqual(overlap.log,['FM-1_69433']);
console.log('PASS  simulated Web MIDI identification, two-stage install, reboot, resume, wrong model and add-on refusal');
