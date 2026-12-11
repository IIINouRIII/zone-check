// Zone Check page: city picker, local times, the 24 hour grid and the best
// hour for a call. All date and time zone maths lives in the C++ core.

(function () {
  'use strict';

  const ZONES = [
    { index: 0, name: 'London', country: 'United Kingdom' },
    { index: 1, name: 'Berlin', country: 'Germany' },
    { index: 2, name: 'Athens', country: 'Greece' },
    { index: 3, name: 'Dubai', country: 'United Arab Emirates' },
    { index: 4, name: 'Kolkata', country: 'India' },
    { index: 5, name: 'Singapore', country: 'Singapore' },
    { index: 6, name: 'Tokyo', country: 'Japan' },
    { index: 7, name: 'Sydney', country: 'Australia' },
    { index: 8, name: 'Sao Paulo', country: 'Brazil' },
    { index: 9, name: 'New York', country: 'United States' },
    { index: 10, name: 'Chicago', country: 'United States' },
    { index: 11, name: 'Los Angeles', country: 'United States' }
  ];
  const WEEKDAYS = ['Sunday', 'Monday', 'Tuesday', 'Wednesday', 'Thursday', 'Friday', 'Saturday'];
  const MONTHS = ['January', 'February', 'March', 'April', 'May', 'June',
                  'July', 'August', 'September', 'October', 'November', 'December'];
  const DEFAULTS = [1, 9, 6];
  const $ = function (id) { return document.getElementById(id); };

  let core = null;
  let chosen = DEFAULTS.slice();
  let hour = null;
  let startHour = 9;
  let endHour = 18;
  let dayStart = 0;
  let dayNumber = 0;
  let dateText = '';
  let data = { best: -1, counts: new Array(24).fill(0) };

  function pad(n) { return (n < 10 ? '0' : '') + n; }

  function byIndex(index) {
    for (let i = 0; i < ZONES.length; i++) if (ZONES[i].index === index) return ZONES[i];
    return ZONES[0];
  }

  function todayValue() {
    const d = new Date();
    return d.getFullYear() + '-' + pad(d.getMonth() + 1) + '-' + pad(d.getDate());
  }

  function offsetText(seconds) {
    const sign = seconds < 0 ? '-' : '+';
    const value = Math.abs(seconds);
    return 'UTC' + sign + Math.floor(value / 3600) + ':' + pad(Math.floor((value % 3600) / 60));
  }

  function snapshot(index, h) {
    const utc = dayStart + h * 3600;
    const offset = core.offset(index, utc);
    const f = core.fields(utc + offset);
    return {
      hh: f[3],
      mm: f[4],
      shift: core.days(f[0], f[1], f[2]) - dayNumber,
      offset: offset,
      work: f[3] >= startHour && f[3] < endHour
    };
  }

  // ------------------------------------------------------------------ read ---

  function readDate() {
    let value = $('date').value;
    if (!value) {
      value = todayValue();
      $('date').value = value;
    }
    const parts = value.split('-').map(Number);
    dayNumber = core.days(parts[0], parts[1], parts[2]);
    dayStart = core.utc(parts[0], parts[1], parts[2], 0, 0);
    dateText = WEEKDAYS[core.weekday(dayNumber)] + ', ' + parts[2] + ' ' +
               MONTHS[parts[1] - 1] + ' ' + parts[0];
  }

  function recompute(jumpToBest) {
    readDate();
    startHour = Number($('start').value);
    endHour = Number($('end').value);
    if (endHour <= startHour) {
      endHour = Math.min(24, startHour + 1);
      $('end').value = endHour;
    }

    if (!chosen.length) {
      data = { best: -1, counts: new Array(24).fill(0) };
      hour = null;
    } else {
      data = core.bestHour(chosen, startHour, endHour, dayStart);
      if (jumpToBest || hour === null || hour < 0 || hour > 23) {
        hour = data.best >= 0 ? data.best : 12;
      }
    }
    render();
  }

  // ---------------------------------------------------------------- render ---

  function renderPalette() {
    const box = $('palette');
    box.innerHTML = '';
    ZONES.forEach(function (z) {
      const b = document.createElement('button');
      b.type = 'button';
      b.textContent = z.name;
      b.title = z.country;
      b.className = chosen.indexOf(z.index) >= 0 ? 'on' : '';
      b.addEventListener('click', function () { toggle(z.index); });
      box.appendChild(b);
    });
  }

  function renderCards() {
    const box = $('cards');
    box.innerHTML = '';
    if (!chosen.length) {
      const p = document.createElement('p');
      p.className = 'hint';
      p.textContent = 'Pick at least one city above.';
      box.appendChild(p);
      return;
    }
    chosen.forEach(function (index) {
      const z = byIndex(index);
      const s = snapshot(index, hour);
      const card = document.createElement('div');
      card.className = 'zone' + (s.work ? ' work' : '');
      card.dataset.zone = index;

      const top = document.createElement('div');
      top.className = 'zone-top';
      const name = document.createElement('span');
      name.className = 'name';
      name.textContent = z.name;
      const remove = document.createElement('button');
      remove.type = 'button';
      remove.className = 'remove';
      remove.setAttribute('aria-label', 'Remove ' + z.name);
      remove.textContent = '\u00d7';
      remove.addEventListener('click', function () { toggle(index); });
      top.appendChild(name);
      top.appendChild(remove);

      const time = document.createElement('div');
      time.className = 'time' + (s.work ? '' : ' off');
      time.textContent = pad(s.hh) + ':' + pad(s.mm);

      const meta = document.createElement('div');
      meta.className = 'meta';
      meta.textContent = offsetText(s.offset) + ' · ' + (s.work ? 'at work' : 'off');
      if (s.shift) {
        const badge = document.createElement('span');
        badge.className = 'badge';
        badge.textContent = s.shift > 0 ? '+1 day' : '-1 day';
        meta.appendChild(badge);
      }

      card.appendChild(top);
      card.appendChild(time);
      card.appendChild(meta);
      box.appendChild(card);
    });
  }

  function renderGrid() {
    const table = $('grid');
    table.innerHTML = '';
    const thead = document.createElement('thead');
    const headRow = document.createElement('tr');
    const corner = document.createElement('th');
    corner.textContent = 'UTC';
    headRow.appendChild(corner);
    for (let h = 0; h < 24; h++) {
      const th = document.createElement('th');
      th.textContent = pad(h);
      th.dataset.hour = h;
      th.title = 'Show ' + pad(h) + ':00 UTC';
      if (h === hour) th.classList.add('picked');
      if (data.best >= 0 && h === data.best) th.classList.add('best');
      headRow.appendChild(th);
    }
    thead.appendChild(headRow);
    table.appendChild(thead);

    const tbody = document.createElement('tbody');
    chosen.forEach(function (index) {
      const z = byIndex(index);
      const row = document.createElement('tr');
      const name = document.createElement('th');
      name.textContent = z.name;
      row.appendChild(name);
      for (let h = 0; h < 24; h++) {
        const s = snapshot(index, h);
        const td = document.createElement('td');
        td.textContent = pad(s.hh);
        td.dataset.hour = h;
        td.dataset.zone = index;
        td.className = s.work ? 'work' : 'off';
        if (data.best >= 0 && h === data.best) td.classList.add('best');
        if (h === hour) td.classList.add('picked');
        td.title = z.name + ' ' + pad(s.hh) + ':' + pad(s.mm) + ' · ' +
                   offsetText(s.offset) + (s.shift ? ' · ' + (s.shift > 0 ? '+1 day' : '-1 day') : '');
        row.appendChild(td);
      }
      tbody.appendChild(row);
    });
    table.appendChild(tbody);
  }

  function renderVerdict() {
    const el = $('verdict');
    const hint = $('verdictHint');
    const rows = $('rows');
    rows.innerHTML = '';

    if (!chosen.length) {
      el.className = 'verdict';
      el.textContent = 'Pick at least one city.';
      hint.textContent = '';
      $('copy').disabled = true;
      return;
    }

    const inside = data.counts[hour] || 0;
    const total = chosen.length;
    el.textContent = pad(hour) + ':00 UTC · ' + inside + ' of ' + total +
                     (total === 1 ? ' city' : ' cities') + ' at work';
    el.className = 'verdict ' + (inside === total ? 'good' : inside === 0 ? 'bad' : 'warn');

    if (data.best < 0) {
      hint.textContent = 'No hour fits this window.';
    } else if (data.best === hour) {
      hint.textContent = 'This is the best hour for these cities on ' + dateText + '.';
    } else {
      hint.textContent = 'The best hour is ' + pad(data.best) + ':00 UTC with ' +
                         data.counts[data.best] + ' of ' + total + ' at work.';
    }

    chosen.forEach(function (index) {
      const z = byIndex(index);
      const s = snapshot(index, hour);
      const row = document.createElement('div');
      row.className = 'row';
      const key = document.createElement('span');
      key.textContent = z.name;
      const value = document.createElement('b');
      value.textContent = pad(s.hh) + ':' + pad(s.mm) + ' · ' + (s.work ? 'at work' : 'off');
      row.appendChild(key);
      row.appendChild(value);
      rows.appendChild(row);
    });

    $('copy').disabled = false;
  }

  function planText() {
    const lines = [];
    lines.push('Zone Check · ' + dateText);
    lines.push('Window ' + pad(startHour) + ':00–' + pad(endHour) + ':00 local');
    lines.push('Best ' + pad(hour) + ':00 UTC, ' + (data.counts[hour] || 0) + ' of ' + chosen.length + ' at work');
    lines.push('');
    chosen.forEach(function (index) {
      const z = byIndex(index);
      const s = snapshot(index, hour);
      lines.push(z.name + '  ' + pad(s.hh) + ':' + pad(s.mm) + '  ' +
                 (s.work ? 'at work' : 'off') + '  ' + offsetText(s.offset) +
                 (s.shift > 0 ? '  +1 day' : s.shift < 0 ? '  -1 day' : ''));
    });
    return lines.join('\n');
  }

  function render() {
    renderPalette();
    if (core) {
      renderCards();
      renderGrid();
      renderVerdict();
    }
  }

  // ----------------------------------------------------------------- wires ---

  function toggle(index) {
    const at = chosen.indexOf(index);
    if (at >= 0) chosen.splice(at, 1);
    else chosen.push(index);
    hour = null;
    recompute(true);
  }

  function copyPlan() {
    const text = planText();
    if (navigator.clipboard && navigator.clipboard.writeText) {
      navigator.clipboard.writeText(text).then(function () {
        $('copy').textContent = 'Copied';
        setTimeout(function () { $('copy').textContent = 'Copy the plan'; }, 1400);
      });
    } else {
      const raw = $('raw');
      raw.textContent = text;
      raw.classList.remove('hidden');
    }
  }

  function fillSelects() {
    const start = $('start');
    const end = $('end');
    for (let h = 0; h < 24; h++) {
      const a = document.createElement('option');
      a.value = h;
      a.textContent = pad(h) + ':00';
      if (h === 9) a.selected = true;
      start.appendChild(a);
    }
    for (let h = 1; h <= 24; h++) {
      const b = document.createElement('option');
      b.value = h;
      b.textContent = pad(h) + ':00';
      if (h === 18) b.selected = true;
      end.appendChild(b);
    }
  }

  function wire() {
    ['date', 'start', 'end'].forEach(function (id) {
      $(id).addEventListener('change', function () {
        hour = null;
        recompute(true);
      });
    });
    $('now').addEventListener('click', function () {
      $('date').value = todayValue();
      hour = null;
      recompute(true);
      const seconds = Date.now() / 1000;
      hour = Math.floor(seconds / 3600) % 24;
      render();
    });
    $('reset').addEventListener('click', function () {
      chosen = DEFAULTS.slice();
      hour = null;
      recompute(true);
    });
    $('copy').addEventListener('click', copyPlan);
    $('grid').addEventListener('click', function (event) {
      const cell = event.target.closest('[data-hour]');
      if (!cell || !core) return;
      hour = Number(cell.dataset.hour);
      render();
    });
  }

  async function boot() {
    const date = $('date');
    date.value = todayValue();
    date.min = '1970-01-01';
    date.max = '2200-12-31';
    fillSelects();
    renderPalette();

    try {
      core = await ZoneCheckCore.load('zone.wasm');
    } catch (err) {
      $('verdict').textContent = 'The C++ core did not load: ' + err.message;
      $('verdict').className = 'verdict bad';
      return;
    }
    wire();
    recompute(true);
  }

  if (document.readyState === 'loading') {
    document.addEventListener('DOMContentLoaded', boot);
  } else {
    boot();
  }
})();
