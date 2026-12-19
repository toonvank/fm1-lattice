// SPDX-License-Identifier: GPL-3.0-only
import {Updater} from './fm1ota.js';
import {checkPackage} from './package.js';

const message = document.querySelector('#message');
const connect = document.querySelector('#connect');
const flash = document.querySelector('#flash');
let pkg, updater, device, resuming, busy = false;
const say = text => { message.textContent = text; };
const errors = {
  addons: 'The FM-1 refused the update because add-ons overlap the firmware. Back them up and remove them in their own editor first.',
  addonsota: 'The loader refused to overwrite existing add-ons. Restore the original firmware before removing the add-ons.',
  inuse: 'The MIDI ports are busy. Close other MIDI programs or tabs and try again.',
  notfound: 'No FM-1 answered. Check the USB data cable, power and MIDI permissions.',
};
function showError(e) {
  say(e.name === 'NotAllowedError' ? 'Allow MIDI and SysEx in site settings and try again.' :
      errors[e.code] || e.message || 'Update interrupted. See recovery instructions below.');
  device?.link.close();
  device = null;
  connect.hidden = false;
  connect.disabled = !pkg;
  flash.hidden = true;
}
async function load(url) {
  const r = await fetch(url, {cache:'no-store'});
  if (!r.ok) throw Error(`Could not load ${url} (${r.status}). Reload this page.`);
  return r;
}
async function prepare() {
  const entry = await (await load('../release.json')).json();
  if (entry.tag !== 'v1.0' || entry.product !== 'FM-1_5288423' || !/^[a-f0-9]{64}$/.test(entry.sha256))
    throw Error('Release information does not match LATTICE v1.0.');
  const bytes = new Uint8Array(await (await load('../lattice.fwsc')).arrayBuffer());
  pkg = await checkPackage(bytes,entry);
  if (!navigator.requestMIDIAccess) {
    say('Web MIDI is unavailable here. Open this page in desktop Chrome or Edge, or download the package below.');
    return;
  }
  say(`LATTICE ${entry.tag} · Release file verified\nReady to connect. Nothing will be written yet.`);
  connect.disabled = false;
}
connect.onclick = async () => {
  connect.disabled = true;
  say('Waiting for MIDI access and the FM-1…');
  try {
    const midi = await navigator.requestMIDIAccess({sysex:true});
    updater = new Updater(midi);
    device = await updater.find();
    if (!device) throw updater.missing();
    const id = device.id;
    resuming = /^ota-FM-1_9\d\d$/.test(id.text);
    if (id.model !== 'FM-1' && !resuming)
      throw Error(`${id.text} is not a compatible FM-1 or update loader. Nothing was written.`);
    say(`${device.name} · ${id.text}\n${resuming ? 'Interrupted update detected. Resume with LATTICE v1.0?' :
      'Install LATTICE v1.0 in place of the current firmware?'}`);
    connect.hidden = true;
    flash.textContent = resuming ? 'Resume installation' : 'Install LATTICE v1.0';
    flash.hidden = false;
    flash.disabled = false;
  } catch (e) { showError(e); }
};
function progress(kind, value) {
  const text = {
    start:'Starting update…', verify:`Checking package · block ${value}`,
    loader:'Waiting for the USB update loader…', write:`Writing firmware · block ${value}`,
    reboot:'Restarting and checking the new firmware…',
    done:`LATTICE v1.0 installed · ${value}\nThe keyboard is ready to play.`
  };
  say(text[kind] + (kind === 'done' ? '' : '\nKeep this tab open and the FM-1 connected.'));
}
flash.onclick = async () => {
  if (busy || !device) return;
  busy = true;
  flash.disabled = true;
  try {
    if (device.link.lost) throw Error('Device disconnected. Connect again.');
    progress('start');
    if (resuming) {
      if (!await updater.resume(pkg.image, progress, pkg.product, device))
        throw Error('Write incomplete. Reconnect in update mode to resume.');
    } else await updater.install(pkg.image, pkg.product, progress, device);
    flash.hidden = true;
  } catch (e) { showError(e); }
  finally { busy = false; }
};
window.addEventListener('beforeunload', e => {
  if (busy) { e.preventDefault(); e.returnValue = ''; }
});
prepare().catch(e => {
  pkg = null;
  showError(e);
});
