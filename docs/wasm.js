// Loader for the C++ core compiled to WebAssembly. No emscripten, no libc:
// the module exports plain C functions and one memory.

(function (root) {
  'use strict';

  function Core(ex) {
    this.ex = ex;
    this.fieldsPtr = ex.zc_alloc(24);
    this.civilPtr = ex.zc_alloc(12);
    this.countsPtr = ex.zc_alloc(96);
    this.zonesPtr = ex.zc_alloc(128);
    if (!this.fieldsPtr || !this.civilPtr || !this.countsPtr || !this.zonesPtr) {
      throw new Error('The core has no memory for the tables.');
    }
    this.fieldsView = new Int32Array(ex.memory.buffer, this.fieldsPtr, 6);
    this.civilView = new Int32Array(ex.memory.buffer, this.civilPtr, 3);
    this.countsView = new Int32Array(ex.memory.buffer, this.countsPtr, 24);
    this.zonesView = new Int32Array(ex.memory.buffer, this.zonesPtr, 32);
  }

  Core.prototype.zones = function () { return this.ex.zc_zones(); };
  Core.prototype.days = function (y, m, d) { return this.ex.zc_days(y, m, d); };
  Core.prototype.weekday = function (days) { return this.ex.zc_weekday(days); };
  Core.prototype.utc = function (y, m, d, hh, mm) { return this.ex.zc_utc(y, m, d, hh, mm); };

  // [year, month, day, hour, minute, weekday]
  Core.prototype.civil = function (days) {
    this.ex.zc_civil(days, this.civilPtr);
    return [this.civilView[0], this.civilView[1], this.civilView[2]];
  };

  Core.prototype.fields = function (seconds) {
    this.ex.zc_fields(seconds, this.fieldsPtr);
    return [this.fieldsView[0], this.fieldsView[1], this.fieldsView[2],
            this.fieldsView[3], this.fieldsView[4], this.fieldsView[5]];
  };

  Core.prototype.base = function (zone) { return this.ex.zc_base(zone); };
  Core.prototype.offset = function (zone, utc) { return this.ex.zc_offset(zone, utc); };
  Core.prototype.dst = function (zone, utc) { return this.ex.zc_dst(zone, utc) === 1; };
  Core.prototype.local = function (zone, utc) { return this.ex.zc_local(zone, utc); };
  Core.prototype.fromLocal = function (zone, local) { return this.ex.zc_from_local(zone, local); };
  Core.prototype.nextChange = function (zone, utc) { return this.ex.zc_next_change(zone, utc); };

  // zones: array of zone indexes. Returns { best, counts } with counts of 24.
  Core.prototype.bestHour = function (zones, start, end, dayStart) {
    const ex = this.ex;
    for (let i = 0; i < zones.length; i++) this.zonesView[i] = zones[i];
    const best = ex.zc_best_hour(zones.length, this.zonesPtr, start, end, dayStart, this.countsPtr);
    return { best: best, counts: Array.from(this.countsView) };
  };

  Core.prototype.selftest = function () { return this.ex.zc_selftest(); };

  async function load(url) {
    const res = await fetch(url);
    if (!res.ok) throw new Error('Cannot load the core (' + res.status + ').');
    const bytes = await res.arrayBuffer();
    const { instance } = await WebAssembly.instantiate(bytes, {});
    if (!instance.exports.zc_best_hour) throw new Error('The core has no zc_best_hour export.');
    return new Core(instance.exports);
  }

  root.ZoneCheckCore = { load: load };
})(typeof window !== 'undefined' ? window : globalThis);
