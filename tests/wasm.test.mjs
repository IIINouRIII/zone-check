// Tests for the Zone Check core, compiled to WebAssembly.

import test from 'node:test';
import assert from 'node:assert/strict';
import { readFile } from 'node:fs/promises';

const bytes = await readFile(new URL('../docs/zone.wasm', import.meta.url));
const { instance } = await WebAssembly.instantiate(bytes, {});
const ex = instance.exports;

const fieldsPtr = ex.zc_alloc(24);
const fieldsView = new Int32Array(ex.memory.buffer, fieldsPtr, 6);

function fields(seconds) {
  ex.zc_fields(seconds, fieldsPtr);
  return Array.from(fieldsView);
}

function near(a, b, tol) {
  return Math.abs(a - b) < tol;
}

test('the module exports the core and twelve zones', () => {
  assert.ok(ex.zc_best_hour, 'zc_best_hour is exported');
  assert.equal(ex.zc_zones(), 12);
});

test('the epoch is day 0 and 2000-01-01 is day 10957', () => {
  assert.equal(ex.zc_days(1970, 1, 1), 0);
  assert.equal(ex.zc_days(2000, 1, 1), 10957);
});

test('weekdays follow the day number', () => {
  assert.equal(ex.zc_weekday(ex.zc_days(1970, 1, 1)), 4);   // Thursday
  assert.equal(ex.zc_weekday(ex.zc_days(2000, 1, 1)), 6);   // Saturday
  assert.equal(ex.zc_weekday(ex.zc_days(2026, 12, 11)), 5); // Friday
});

test('a date and its day number agree in both directions', () => {
  const days = ex.zc_days(2024, 2, 29);
  const civilPtr = ex.zc_alloc(12);
  ex.zc_civil(days, civilPtr);
  const civil = new Int32Array(ex.memory.buffer, civilPtr, 3);
  assert.deepEqual(Array.from(civil), [2024, 2, 29]);
});

test('fields of an instant', () => {
  const f = fields(ex.zc_utc(2026, 12, 11, 12, 30));
  assert.deepEqual(f.slice(0, 5), [2026, 12, 11, 12, 30]);
  assert.equal(f[5], 5);
});

test('winter and summer offsets in Europe', () => {
  assert.equal(ex.zc_offset(1, ex.zc_utc(2026, 1, 15, 12, 0)), 3600);
  assert.equal(ex.zc_offset(1, ex.zc_utc(2026, 7, 15, 12, 0)), 7200);
  assert.equal(ex.zc_offset(0, ex.zc_utc(2026, 7, 15, 12, 0)), 3600);
});

test('the European switch is the last Sunday of March at 01:00 UTC', () => {
  assert.equal(ex.zc_offset(1, ex.zc_utc(2026, 3, 29, 0, 59)), 3600);
  assert.equal(ex.zc_offset(1, ex.zc_utc(2026, 3, 29, 1, 0)), 7200);
  assert.equal(ex.zc_next_change(1, ex.zc_utc(2026, 1, 1, 0, 0)), ex.zc_utc(2026, 3, 29, 1, 0));
});

test('the United States switch on the second Sunday of March', () => {
  assert.equal(ex.zc_offset(9, ex.zc_utc(2026, 3, 8, 6, 59)), -18000);
  assert.equal(ex.zc_offset(9, ex.zc_utc(2026, 3, 8, 7, 0)), -14400);
  assert.equal(ex.zc_offset(9, ex.zc_utc(2026, 7, 15, 12, 0)), -14400);
});

test('Tokyo and Kolkata never change', () => {
  assert.equal(ex.zc_offset(6, ex.zc_utc(2026, 1, 15, 12, 0)), 32400);
  assert.equal(ex.zc_offset(6, ex.zc_utc(2026, 7, 15, 12, 0)), 32400);
  assert.equal(ex.zc_offset(4, ex.zc_utc(2026, 7, 15, 12, 0)), 19800);
  assert.equal(ex.zc_next_change(6, ex.zc_utc(2026, 1, 1, 0, 0)), 0);
});

test('Sydney is the other way round', () => {
  assert.equal(ex.zc_offset(7, ex.zc_utc(2026, 1, 15, 0, 0)), 39600);
  assert.equal(ex.zc_offset(7, ex.zc_utc(2026, 7, 15, 0, 0)), 36000);
});

test('local time follows the offset', () => {
  const utc = ex.zc_utc(2026, 7, 15, 12, 0);
  const berlin = fields(ex.zc_local(1, utc));
  assert.equal(berlin[3], 14);
  const kolkata = fields(ex.zc_local(4, utc));
  assert.equal(kolkata[3], 17);
  assert.equal(kolkata[4], 30);
  assert.ok(near(ex.zc_from_local(1, ex.zc_local(1, utc)), utc, 1));
});

test('the best hour is found and counted', () => {
  const zonesPtr = ex.zc_alloc(12);
  const countsPtr = ex.zc_alloc(96);
  const zonesView = new Int32Array(ex.memory.buffer, zonesPtr, 3);
  zonesView.set([1, 9, 6]);
  const dayStart = ex.zc_utc(2026, 12, 11, 0, 0);
  const best = ex.zc_best_hour(3, zonesPtr, 9, 18, dayStart, countsPtr);
  const counts = Array.from(new Int32Array(ex.memory.buffer, countsPtr, 24));
  assert.ok(best >= 0 && best < 24);
  assert.equal(counts[best], 2);
  assert.equal(best, 14);
  assert.equal(counts.filter((c) => c === 2).length, 4);
});

test('an empty window is rejected', () => {
  const zonesPtr = ex.zc_alloc(12);
  const countsPtr = ex.zc_alloc(96);
  new Int32Array(ex.memory.buffer, zonesPtr, 1).set([1]);
  assert.equal(ex.zc_best_hour(1, zonesPtr, 18, 9, 0, countsPtr), -1);
  assert.equal(ex.zc_best_hour(0, zonesPtr, 9, 18, 0, countsPtr), -1);
});

test('the core self test passes 10 of 10', () => {
  assert.equal(ex.zc_selftest(), 10);
});

test('the wasm stays small', () => {
  assert.ok(bytes.byteLength < 20000, 'got ' + bytes.byteLength + ' bytes');
});
