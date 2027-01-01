const fs = require('fs');
const path = require('path');
const assert = require('assert');

const root = path.resolve(__dirname, '..');
const web = path.join(root, 'web');
const pix = new Function(
  fs.readFileSync(path.join(web, 'pixels.js'), 'utf8') + ';return {spans,pixels12};'
)();
function glyphIndex(cp) {
  let off = 0;
  for (const [a, b] of pix.spans) {
    if (cp >= a && cp <= b) return off + cp - a;
    off += b - a + 1;
  }
  return 63 - 32;
}
const al = new Function(
  'spans', 'pixels12', 'glyphIndex',
  fs.readFileSync(path.join(web, 'almanac.js'), 'utf8') +
    ';return {festivalSets,festivalBlob,festBitmap,festivalMatch};'
)(pix.spans, pix.pixels12, glyphIndex);
const codec = new Function(
  fs.readFileSync(path.join(web, 'sky.js'), 'utf8') + ';' +
  fs.readFileSync(path.join(web, 'codec.js'), 'utf8') +
  ';return {sky,parts,message,unpackRecord};'
)();

const sets = al.festivalSets;
assert.deepStrictEqual(Object.keys(sets), ['cn', 'cn_all', 'cn_greg', 'cn_lunar', 'us', 'jp', 'off']);
assert.strictEqual(sets.cn.items.length, 27);
assert.strictEqual(sets.cn_all.items.length, 40);
assert.strictEqual(sets.cn_greg.items.length, 27);
assert.strictEqual(sets.cn_lunar.items.length, 0);
assert.strictEqual(sets.us.items.length, 16);
assert.strictEqual(sets.jp.items.length, 15);
for (const key of Object.keys(sets)) {
  const s = sets[key];
  assert(s.items.length <= 40, key + ' exceeds 40 entries');
  const blob = al.festivalBlob(key);
  assert.deepStrictEqual(Array.from(blob.subarray(0, 4)), [0x46, 0x43, s.lunar ? 1 : 0, s.items.length], key + ' header');
  assert.strictEqual(blob.length, 4 + 50 * s.items.length, key + ' length');
  for (let i = 0; i < s.items.length; i++) {
    const v = s.items[i], o = 4 + i * 50, floating = v.d === undefined;
    assert(v.m >= 1 && v.m <= 12, key + ' month');
    if (floating) {
      assert(Number.isInteger(v.weekday) && v.weekday >= 0 && v.weekday <= 6, key + ' weekday');
      assert(Number.isInteger(v.start) && v.start >= 1 && v.start + 6 <= 36, key + ' start');
      assert.strictEqual(blob[o], 0x80 | v.m, key + ' weekday rule0');
      assert.strictEqual(blob[o + 1], (v.weekday << 5) | v.start, key + ' weekday rule1');
    } else {
      assert(Number.isInteger(v.d) && v.d >= 1 && v.d <= 31, key + ' day');
      assert.strictEqual(blob[o], v.m, key + ' fixed rule0');
      assert.strictEqual(blob[o + 1], v.d, key + ' fixed rule1');
    }
    const units = Array.from(v.label).reduce((n, c) => n + (c.codePointAt(0) < 127 ? 6 : 12), 0);
    assert(units > 0 && units <= 24, key + ' label width: ' + v.label);
    let nonzero = 0;
    for (let j = 0; j < 48; j++) nonzero |= blob[o + 2 + j];
    assert(nonzero, key + ' empty bitmap: ' + v.label);
  }
  // Every rule fires in a leap year and no day is claimed by two entries.
  const fired = new Set();
  for (let m = 0; m < 12; m++) {
    for (let d = 1; d <= new Date(2028, m + 1, 0).getDate(); d++) {
      const now = new Date(2028, m, d);
      const hits = s.items.filter(v => v.d !== undefined
        ? v.m === m + 1 && v.d === d
        : v.m === m + 1 && now.getDay() === v.weekday && d >= v.start && d < v.start + 7);
      assert(hits.length <= 1, key + ' colliding rules on ' + (m + 1) + '/' + d);
      const match = al.festivalMatch(now, s.items);
      assert.strictEqual(match, hits[0] || null, key + ' matcher disagrees on ' + (m + 1) + '/' + d);
      if (match) fired.add(match);
    }
  }
  assert.strictEqual(fired.size, s.items.length, key + ' has a rule that never fires');
}

assert.strictEqual(al.festivalMatch(new Date(2026, 4, 10), sets.cn.items).label, '母亲');
assert.strictEqual(al.festivalMatch(new Date(2026, 4, 3), sets.cn.items), null);
assert.strictEqual(al.festivalMatch(new Date(2026, 5, 21), sets.cn.items).label, '父亲');
assert.strictEqual(al.festivalMatch(new Date(2026, 10, 26), sets.cn.items).label, '感恩');
assert.strictEqual(al.festivalMatch(new Date(2026, 10, 19), sets.cn.items), null);
assert.strictEqual(al.festivalMatch(new Date(2026, 4, 25), sets.us.items).label, '阵亡');
assert.strictEqual(al.festivalMatch(new Date(2026, 4, 18), sets.us.items), null);
assert.strictEqual(al.festivalMatch(new Date(2027, 8, 18), sets.cn_all.items).label, '918');
assert.strictEqual(al.festivalBlob('cn').length, 1354);
assert.strictEqual(al.festivalBlob('cn_all').length, 2004);

const black = new Uint8Array(2756), red = new Uint8Array(2756);
const small = al.festivalBlob('cn_lunar');
for (const preloaded of [true, false]) {
  const bare = codec.parts(black, red, 7, 16, 0, true, 88, preloaded, []);
  const q = codec.parts(black, red, 7, 16, 0, true, 88, preloaded, small);
  assert.strictEqual(q.length, bare.length);
  for (let i = 0; i < q.length - 1; i++) assert.deepStrictEqual(q[i], bare[i]);
  const last = q[q.length - 1], base = bare[bare.length - 1];
  for (let i = 0; i <= 200; i++) assert.strictEqual(last[i], base[i], 'payload clobbered at ' + i);
  assert.deepStrictEqual(Array.from(last.subarray(201, 205)), [0x46, 0x43, 1, 0]);
  assert.deepStrictEqual(Array.from(last.subarray(201, 201 + small.length)), Array.from(small));
  assert.throws(() => codec.parts(black, red, 7, 16, 0, true, 88, preloaded, new Uint8Array(500)), /节日资源过大/);
}

for (const key of ['cn', 'cn_all', 'us', 'jp']) {
  const blob = al.festivalBlob(key), chunks = Math.ceil(blob.length / 696);
  assert(chunks === (key === 'cn_all' ? 3 : 2), key + ' resource chunks');
  const canvas = codec.parts(black, red, 7, 16, 0, true, 88, true, []);
  assert.strictEqual(canvas.length, 1);
  const now = new Date(2027, 0, 1, 16, 50, 10);
  let rebuilt = Buffer.alloc(0);
  for (let part = 0; part < chunks; part++) {
    const body = new Uint8Array(700);
    body.set([0x52, part, chunks, 0]);
    body.set(blob.subarray(part * 696, (part + 1) * 696), 4);
    let wire = codec.message(part + canvas.length, body, now, 3);
    const parsed = codec.unpackRecord(wire);
    assert.strictEqual(parsed.kind, 3);
    assert.strictEqual(parsed.ack, false);
    assert.deepStrictEqual(Array.from(parsed.body), Array.from(body));
    wire[5] |= 128;
    assert.strictEqual(codec.unpackRecord(wire).ack, true);
    rebuilt = Buffer.concat([rebuilt, Buffer.from(parsed.body.subarray(4, 700))]);
  }
  assert(rebuilt.subarray(0, blob.length).equals(Buffer.from(blob)), key + ' rebuild');
}
const valid = codec.message(2, new Uint8Array(700), new Date(2027, 0, 1), 2);
assert.strictEqual(codec.unpackRecord(valid).kind, 2);
const badKind = valid.slice(); badKind[1] = 4; assert.strictEqual(codec.unpackRecord(badKind), null);
const badCrc = valid.slice(); badCrc[20] ^= 1; assert.strictEqual(codec.unpackRecord(badCrc), null);
console.log('festival packs, rules, bitmap limits, resource chunking and ACK kinds OK');
