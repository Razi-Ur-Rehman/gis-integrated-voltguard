'use strict';
/* SVG charts for the dashboard. No libraries. */
const Charts = (() => {
  const NS = 'http://www.w3.org/2000/svg';
  const css = (name) => getComputedStyle(document.documentElement).getPropertyValue(name).trim();
  const CAT = { 'Shiftable': '--cat-shift', 'Time-Bound': '--cat-time', 'Backup': '--cat-ups' };

  function el(tag, attrs = {}, text) {
    const n = document.createElementNS(NS, tag);
    for (const [k, v] of Object.entries(attrs)) n.setAttribute(k, v);
    if (text !== undefined) n.textContent = text;
    return n;
  }
  function svg(w, h) { return el('svg', { viewBox: `0 0 ${w} ${h}`, role: 'img' }); }
  const minutes = (hhmm) => { const [h, m] = hhmm.split(':').map(Number); return h * 60 + m; };
  const esc = (s) => String(s).replace(/[&<>"]/g, (c) => ({ '&': '&amp;', '<': '&lt;', '>': '&gt;', '"': '&quot;' }[c]));

  const tip = () => document.getElementById('tooltip');
  function hover(node, html) {
    node.addEventListener('mousemove', (e) => {
      const t = tip(); t.innerHTML = html; t.classList.remove('hidden');
      t.style.left = `${Math.min(e.clientX + 14, window.innerWidth - 360)}px`; t.style.top = `${e.clientY + 14}px`;
    });
    node.addEventListener('mouseleave', () => tip().classList.add('hidden'));
  }

  /** Gantt chart: one row per appliance over 24 h, predicted risk shaded behind. */
  function gantt(box, schedule, riskLevels) {
    const L = 180, R = 20, W = 1000, rowH = 36, top = 26;
    const rows = [...schedule].sort((a, b) => (a.StartTime ? minutes(a.StartTime) : 9999) - (b.StartTime ? minutes(b.StartTime) : 9999));
    const H = top + rows.length * rowH + 30;
    const s = svg(W, H);
    const x = (min) => L + (W - L - R) * (min / 1440);
    riskLevels.forEach((lv, i) => {
      if (lv < 2) return;
      s.append(el('rect', { x: x(i * 15), y: top - 6, width: x(15) - x(0) + 0.5, height: rows.length * rowH + 6,
        fill: css(lv === 3 ? '--risk-high' : '--risk-mod') }));
    });
    for (let h = 0; h <= 24; h += 3) {
      s.append(el('line', { x1: x(h * 60), x2: x(h * 60), y1: top - 6, y2: top + rows.length * rowH, stroke: css('--line') }));
      s.append(el('text', { x: x(h * 60), y: top + rows.length * rowH + 18, 'text-anchor': 'middle', 'font-size': 12,
        fill: css('--muted') }, `${String(h).padStart(2, '0')}:00`));
    }
    rows.forEach((r, i) => {
      const y = top + i * rowH;
      s.append(el('text', { x: 0, y: y + 15, 'font-size': 13, 'font-weight': 600, fill: css('--text') }, r.Appliance));
      s.append(el('text', { x: 0, y: y + 29, 'font-size': 11, fill: css('--muted') }, `${r.PowerWatts} W \u00b7 P${r.Priority}`));
      const info = `<b>${esc(r.Appliance)}</b> (${esc(r.Category)}, ${esc(r.PowerWatts)} W)<br>${esc(r.Status)}` +
        `${r.StartTime ? ` \u00b7 ${esc(r.StartTime)}\u2013${esc(r.EndTime)}` : ''}<br>${esc(r.Explanation)}`;
      if (!r.StartTime) {
        const t = el('text', { x: L + 6, y: y + 22, 'font-size': 12.5, fill: css('--red'), 'font-weight': 600 },
          'Unscheduled \u2014 hover for the reason');
        hover(t, info); s.append(t); return;
      }
      const x1 = x(minutes(r.StartTime)), x2 = x(minutes(r.EndTime));
      const bar = el('rect', { x: x1, y: y + 7, width: Math.max(3, x2 - x1), height: 20, rx: 4,
        fill: css(CAT[r.Category] || '--cat-shift'),
        stroke: r.Status.includes('Risk') ? css('--amber') : 'none', 'stroke-width': 2.5 });
      hover(bar, info); s.append(bar);
      s.append(el('text', { x: x2 + 6, y: y + 22, 'font-size': 11.5, fill: css('--muted') }, `${r.StartTime}\u2013${r.EndTime}`));
    });
    box.replaceChildren(s);
  }

  /** Bars of the peak load in each hour with the household limit as a dashed line. */
  function load(box, hours, maxLoad) {
    const W = 560, H = 230, L = 46, B = 26, T = 12;
    const s = svg(W, H);
    const top = Math.max(maxLoad, ...hours.map((h) => h.peakLoad)) * 1.08 || 1;
    const y = (v) => T + (H - T - B) * (1 - v / top);
    const bw = (W - L) / 24;
    [0, 0.5, 1].forEach((f) => {
      const v = Math.round(maxLoad * f);
      s.append(el('text', { x: L - 6, y: y(v) + 4, 'text-anchor': 'end', 'font-size': 11, fill: css('--muted') }, v));
    });
    hours.forEach((h, i) => {
      const r = el('rect', { x: L + i * bw + 2, y: y(h.peakLoad), width: bw - 4, height: Math.max(0, y(0) - y(h.peakLoad)),
        rx: 3, fill: h.peakLoad > maxLoad * 0.85 ? css('--amber') : css('--teal') });
      hover(r, `<b>${String(h.hour).padStart(2, '0')}:00</b> peak ${h.peakLoad} W<br>${esc(h.running.join(', ') || 'nothing running')}`);
      s.append(r);
      if (i % 3 === 0) s.append(el('text', { x: L + i * bw + bw / 2, y: H - 8, 'text-anchor': 'middle', 'font-size': 11,
        fill: css('--muted') }, String(h.hour).padStart(2, '0')));
    });
    s.append(el('line', { x1: L, x2: W, y1: y(maxLoad), y2: y(maxLoad), stroke: css('--red'), 'stroke-dasharray': '6 4', 'stroke-width': 1.5 }));
    s.append(el('text', { x: W - 4, y: y(maxLoad) - 5, 'text-anchor': 'end', 'font-size': 11, fill: css('--red') }, `limit ${maxLoad} W`));
    box.replaceChildren(s);
  }

  /** Two small bar groups: peak load and exposure for each strategy. */
  function compare(box, rows, selected, maxLoad) {
    const W = 520, rowH = 30;
    const s = svg(W, 300);
    const maxExp = Math.max(0.01, ...rows.map((r) => r.exposure));
    const sections = [['Peak load (W)', (r) => r.peakLoad, Math.max(maxLoad, ...rows.map((r) => r.peakLoad)), (v) => `${v} W`],
      ['Outage-risk exposure (risk-hours)', (r) => r.exposure, maxExp, (v) => v.toFixed(2)]];
    let y = 14;
    sections.forEach(([title, get, top, fmt]) => {
      s.append(el('text', { x: 0, y, 'font-size': 12, 'font-weight': 600, fill: css('--muted') }, title));
      y += 10;
      rows.forEach((r) => {
        const on = r.strategy === selected;
        s.append(el('text', { x: 0, y: y + 15, 'font-size': 12, fill: css('--text'), 'font-weight': on ? 700 : 400 }, r.strategy));
        const w = (W - 230) * (get(r) / top);
        s.append(el('rect', { x: 160, y: y + 4, width: Math.max(2, w), height: 16, rx: 3, fill: css(on ? '--teal' : '--cat-shift'), opacity: on ? 1 : 0.55 }));
        s.append(el('text', { x: 166 + Math.max(2, w), y: y + 16, 'font-size': 11.5, fill: css('--muted') }, fmt(get(r))));
        y += rowH - 6;
      });
      y += 22;
    });
    s.setAttribute('viewBox', `0 0 ${W} ${y}`);
    box.replaceChildren(s);
  }

  /** Zone polygons coloured by average outage hours, with outage report points. */
  function map(box, geo, stats, selectedZone, onPick) {
    const feats = geo.zones.features;
    const all = feats.flatMap((f) => f.geometry.coordinates[0]);
    const [x0, x1] = [Math.min(...all.map((c) => c[0])), Math.max(...all.map((c) => c[0]))];
    const [y0, y1] = [Math.min(...all.map((c) => c[1])), Math.max(...all.map((c) => c[1]))];
    const k = Math.cos(((y0 + y1) / 2) * Math.PI / 180);
    const W = 260, P = 6, sc = (W - 2 * P) / ((x1 - x0) * k), H = (y1 - y0) * sc + 2 * P;
    const pr = ([lon, lat]) => [P + (lon - x0) * k * sc, P + (y1 - lat) * sc];
    const s = svg(W, H);
    const byId = Object.fromEntries(stats.map((z) => [z.zoneId, z]));
    feats.forEach((f) => {
      const id = f.properties.zone_id, z = byId[id], h = z ? z.avgHoursPerDay : 0;
      const fill = css(h >= 3 ? '--zone-high' : h >= 1.5 ? '--zone-mod' : '--zone-low');
      const p = el('polygon', { points: f.geometry.coordinates[0].map((c) => pr(c).join(',')).join(' '), fill,
        stroke: id === selectedZone ? css('--navy') : '#fff', 'stroke-width': id === selectedZone ? 3 : 1.5, cursor: 'pointer' });
      hover(p, `<b>Zone ${esc(id)}</b> ${esc(f.properties.zone_name)}<br>${z ? `${z.avgHoursPerDay} h/day \u00b7 ${z.records} records` : 'no data'}`);
      p.addEventListener('click', () => onPick(id));
      s.append(p);
    });
    geo.points.forEach((c) => {
      if (c[0] < x0 || c[0] > x1 || c[1] < y0 || c[1] > y1) return;
      const [cx, cy] = pr(c);
      s.append(el('circle', { cx, cy, r: 1.6, fill: css('--navy'), opacity: 0.7, 'pointer-events': 'none' }));
    });
    feats.forEach((f) => {
      const ring = f.geometry.coordinates[0].slice(0, -1).map(pr);
      const cx = ring.reduce((a, c) => a + c[0], 0) / ring.length, cy = ring.reduce((a, c) => a + c[1], 0) / ring.length;
      s.append(el('text', { x: cx, y: cy + 5, 'text-anchor': 'middle', 'font-size': 15, 'font-weight': 700, fill: css('--navy'),
        'pointer-events': 'none', 'paint-order': 'stroke', stroke: '#fff', 'stroke-width': 3 }, f.properties.zone_id));
    });
    box.replaceChildren(s);
  }

  return { gantt, load, compare, map, esc };
})();
