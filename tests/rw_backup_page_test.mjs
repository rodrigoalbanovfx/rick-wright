// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Rodrigo Albano
// tools/rw_backup.html's protocol part against a pretend instrument that answers as firmware/src/rw_backup.h does:
// a whole backup, the file's checks, a whole restore, a damaged part, a running transport.
//   node tests/rw_backup_page_test.mjs
import { readFileSync } from "node:fs";
const html = readFileSync(new URL("../tools/rw_backup.html", import.meta.url), "utf8");
const core = html.slice(html.indexOf("// core-begin"), html.indexOf("// core-end"));
const api = new Function(core + "\nreturn { sevens, eights, sum14, backup, restore, readFile, PACKED };")();

let bad = 0;
const check = (c, what) => { if (!c) { console.log("FAIL: " + what); bad++; } };

// the same vector tests/rw_backup_test.c holds: 01 80 FF -> 00 60 1F 70
check(api.sevens([0x01, 0x80, 0xFF]).join() === "0,96,31,112", "the bit stream's vector");
const all = Uint8Array.from({ length: 256 }, (_, i) => 255 - i);
check(api.sevens(all).length === 293 && api.PACKED === 293, "293 sevens for 256 bytes");
check(api.eights(api.sevens(all), 256).join() === all.join(), "the bit stream both ways");

// the pretend instrument
const AREAS = [1, 2, 8, 32], SECTOR = 4096;
function instrument() {
  const mem = AREAS.map((n, a) => Uint8Array.from({ length: n * SECTOR }, (_, i) => (i * 7 + a * 31 + (i >> 9)) & 0xFF));
  const dev = { mem, held: false, running: false, ended: false, damageGet: 0, damagePut: 0, wipes: 0, puts: 0 };
  dev.ask = async m => {
    const op = m[4], q = m.slice(5, -1), r = [0xF0, 0x7D, 0x52, 0x57, op];
    const where = part => {
      const a = q[0], s = q[1] | q[2] << 7;
      return a < AREAS.length && s < AREAS[a] && part < 16 ? [a, s * SECTOR + part * 256] : null;
    };
    if (op === 1) r.push(1, dev.running ? 1 : 0, AREAS.length, ...AREAS.flatMap(n => [n & 0x7F, n >> 7]), ...Array.from("0.9-test", c => c.charCodeAt(0)));
    else if (op === 2) {
      const w = where(q[3]); r.push(...q.slice(0, 4));
      if (!w) r.push(1);
      else {
        const bytes = mem[w[0]].slice(w[1], w[1] + 256), s = api.sum14(bytes), p = api.sevens(bytes);
        if (dev.damageGet) { dev.damageGet--; p[5] ^= 1; }
        r.push(0, ...p, s & 0x7F, s >> 7);
      }
    } else if (op === 3) {
      const w = where(0); r.push(...q.slice(0, 3));
      if (!w) r.push(1); else { dev.held = true; dev.wipes++; mem[w[0]].fill(0xFF, w[1], w[1] + SECTOR); r.push(0); }
    } else if (op === 4) {
      const w = where(q[3]); r.push(...q.slice(0, 4));
      if (!w || q.length !== 4 + 293 + 2) r.push(1);
      else {
        const p = q.slice(4, 4 + 293);
        if (dev.damagePut) { dev.damagePut--; p[9] ^= 2; }
        const bytes = api.eights(p, 256);
        if (api.sum14(bytes) !== (q[297] | q[298] << 7)) r.push(3);
        else if (!dev.held) r.push(4);
        else { dev.puts++; for (let i = 0; i < 256; i++) mem[w[0]][w[1] + i] &= bytes[i]; r.push(0); }
      }
    } else if (op === 5) { r.push(0); dev.ended = true; }
    r.push(0xF7);
    check(r.slice(1, -1).every(b => b < 0x80), "an answer with a byte over 7 bits");
    check(m.slice(1, -1).every(b => b < 0x80) && m.length <= 642, "a request with a byte over 7 bits, or too long");
    return r;
  };
  return dev;
}
const image = dev => Buffer.concat(dev.mem.map(m => Buffer.from(m)));

// a backup, with one part damaged on the way (read again)
const one = instrument(); one.damageGet = 1;
let seen = 0;
const { file, version } = await api.backup(one.ask, x => { seen = x; });
check(version === "0.9-test" && seen === 1, "the version and the progress");
check(file.length === 5 + 1 + 8 + 16 + 43 * SECTOR, "the file's length");
const parsed = api.readFile(file);
check(parsed.areas.join() === "1,2,8,32" && parsed.version === "0.9-test", "the file's head");
check(Buffer.from(parsed.data).equals(image(one)), "the file holds the storage to the byte");

// the file's checks
const throws = (f, what) => { try { f(); check(false, what); } catch { /* as it should */ } };
throws(() => api.readFile(file.slice(0, file.length - 1)), "a cut file was taken");
throws(() => api.readFile(Uint8Array.from([1, 2, 3, 4, 5, 6, 7])), "a foreign file was taken");

// a restore into an instrument holding something else, one part damaged on the way (sent again)
const two = instrument();
two.mem.forEach(m => m.fill(0x00)); two.damagePut = 1;
check(await api.restore(two.ask, file) === "0.9-test", "the restore's version");
check(Buffer.from(image(two)).equals(image(one)) && two.ended && two.wipes === 43, "the storage after the restore");

// a running transport: neither way
const three = instrument(); three.running = true;
for (const job of [() => api.backup(three.ask), () => api.restore(three.ask, file)]) {
  let refused = false;
  try { await job(); } catch { refused = true; }
  check(refused && !three.held, "it went on with the transport running");
}

// a file with another layout is refused before anything is emptied
const other = file.slice(); other[6] = 2;
const four = instrument();
let refused = false;
try { await api.restore(four.ask, other.subarray(0, other.length)); } catch { refused = true; }
check(refused && !four.held, "a file with another layout was written");

console.log(bad ? bad + " FAILED" : "rw_backup page: all checks passed");
process.exit(bad ? 1 : 0);
