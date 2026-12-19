// SPDX-License-Identifier: GPL-3.0-only
const BLOCKS = 20, BLK = 0x30, KEEP = 0x2F;
const LOADER_MARK = "FELUCCA-LOADER-1";
// ------------------------------------------------------------------ the package ---

// the package identity ("FM-1_921"): one marker byte after each of the first 20 blocks
export function productOf(raw) {
  let s = "";
  for (let i = 0; i < BLOCKS; i++) {
    const m = raw[i * BLK + KEEP];
    if (m !== 0x7D) s += String.fromCharCode((m - i - 1) & 0xFF);
  }
  return s;
}

// the image the FM-1 reads during an update: the package without the 20 marker bytes
export function logicalImage(raw) {
  const out = new Uint8Array(raw.length - BLOCKS);
  for (let i = 0; i < BLOCKS; i++) out.set(raw.subarray(i * BLK, i * BLK + KEEP), i * KEEP);
  out.set(raw.subarray(BLOCKS * BLK), BLOCKS * KEEP);
  return out;
}

function crc16(d, crc = 0) {                        // CRC-16/XMODEM, as the package and the FM-1 use
  for (const b of d) {
    crc ^= b << 8;
    for (let k = 0; k < 8; k++) crc = crc & 0x8000 ? ((crc << 1) ^ 0x1021) & 0xFFFF : (crc << 1) & 0xFFFF;
  }
  return crc;
}

function dec(b) {                                   // JieLi's ENC stream cipher (its own inverse)
  const out = Uint8Array.from(b);
  let key = 0xFFFF;
  for (let i = 0; i < out.length; i++) {
    out[i] ^= key & 0xFF;
    key = ((key << 1) ^ (key & 0x8000 ? 0x1021 : 0)) & 0xFFFF;
  }
  return out;
}

const u16 = (b, o) => b[o] | (b[o + 1] << 8);
const u32 = (b, o) => (b[o] | (b[o + 1] << 8) | (b[o + 2] << 16) | (b[o + 3] << 24)) >>> 0;

// what is wrong with the update image (header, file list, each file's CRC), or null: the FM-1 only checks the
// loader before it rewrites the firmware, so a damaged file is caught here (tools/fm1_install.py package_damage)
export function packageDamage(image) {
  if (image.length < 0x40) return "too short";
  const hdr = dec(image.subarray(0, 0x40));
  if (crc16(hdr.subarray(2, 0x40)) !== u16(hdr, 0)) return "header CRC";
  const count = u16(hdr, 8);
  if (count < 1 || count > 8 || image.length < 0x40 + 0x50 * count) return "file list";
  const list = image.subarray(0x40, 0x40 + 0x50 * count);
  if (crc16(list) !== u16(hdr, 2)) return "file list CRC";
  for (let i = 0; i < count; i++) {
    const e = dec(list.subarray(i * 0x50, (i + 1) * 0x50));
    const off = u32(e, 8), size = u32(e, 12);
    const name = new TextDecoder().decode(e.subarray(0x40, 0x50)).split("\0")[0];
    if (off + size > image.length) return `${name}: cut short`;
    if (crc16(image.subarray(off, off + size)) !== u16(e, 4)) return `${name}: CRC`;
  }
  return null;
}

async function sha256hex(bytes) {
  const h = new Uint8Array(await crypto.subtle.digest("SHA-256", bytes));
  return [...h].map((b) => b.toString(16).padStart(2, "0")).join("");
}

function hasLoader(raw) {
  const mark = new TextEncoder().encode(LOADER_MARK);
  outer: for (let i = 0; i + mark.length <= raw.length; i++) {
    for (let k = 0; k < mark.length; k++) if (raw[i + k] !== mark[k]) continue outer;
    return true;
  }
  return false;
}

function fail(code, msg) { const e = new Error(msg); e.code = code; return e; }

// a package's bytes, checked: -> { product, image }
export async function checkPackage(raw, entry) {
  if (entry.sha256 && await sha256hex(raw) !== entry.sha256)
    throw fail("badpkg", `${entry.file} is not the release's file (SHA-256 differs)`);
  if (raw.length < BLOCKS * BLK) throw fail("badpkg", `${entry.file}: too short`);
  const product = productOf(raw);
  if (!/^[^_]+_\d+$/.test(product) || (entry.product && product !== entry.product))
    throw fail("badpkg", `${entry.file}: identity ${product}`);
  if (!hasLoader(raw)) throw fail("badpkg", `${entry.file}: no update loader in it`);
  const image = logicalImage(raw);
  const bad = packageDamage(image);
  if (bad) throw fail("badpkg", `${entry.file}: ${bad}`);
  return { product, image };
}
