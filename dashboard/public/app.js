'use strict';
/* Dashboard controller: reads the settings, calls the API, renders the results. */
(() => {
  const $ = (id) => document.getElementById(id);
  const esc = Charts.esc;
  const state = { geo: null, zones: [], lastPlan: null };

  async function api(path, params = {}) {
    const res = await fetch(`${path}?${new URLSearchParams(params)}`);
    const body = await res.json();
    if (!res.ok) throw new Error(body.error || `Request failed (${res.status})`);
    return body;
  }
  function alertBox(msg) { $('alert').textContent = msg || ''; $('alert').classList.toggle('hidden', !msg); }
  function tag(status) {
    if (status === 'Scheduled') return '<span class="tag ok">Scheduled</span>';
    if (status.includes('Risk')) return '<span class="tag warn">Risk warning</span>';
    return '<span class="tag bad">Unscheduled</span>';
  }

  function renderKpis(p) {
    const s = p.summary, ups = p.schedule.find((r) => r.Category === 'Backup');
    const pct = s.maxLoad ? Math.round((s.peakLoad / s.maxLoad) * 100) : 0;
    const cards = [
      ['Scheduled', `${s.scheduled ?? '-'} / ${s.total ?? '-'}`, `${s.unscheduled ?? 0} unscheduled`, s.unscheduled ? 'warn' : ''],
      ['Peak load', `${s.peakLoad ?? '-'} W`, `<div class="bar"><i style="width:${Math.min(pct, 100)}%"></i></div>${pct}% of ${s.maxLoad} W limit`, ''],
      ['Outage exposure', `${(s.exposure ?? 0).toFixed(2)}`, 'risk-hours (lower is better)', s.exposure > 0 ? 'warn' : ''],
      ['Risk warnings', `${s.riskWarnings ?? 0}`, 'placed in a risky slot', s.riskWarnings ? 'warn' : ''],
      ['UPS charged by', ups && ups.EndTime ? ups.EndTime : '\u2014', ups && ups.StartTime ? `charging ${ups.StartTime}\u2013${ups.EndTime}` : 'no UPS placed', ''],
      ['Constraint audit', s.auditPassed ? 'Passed' : 'Failed', 'load, windows, durations, overlaps', s.auditPassed ? '' : 'bad'],
    ];
    $('kpis').innerHTML = cards.map(([l, v, sub, cls]) =>
      `<div class="kpi ${cls}"><div class="label">${l}</div><div class="value">${v}</div><div class="sub">${sub}</div></div>`).join('');
  }

  function renderWindows(ws) {
    $('windows').innerHTML = ws.length ? ws.map((w) => `<div class="window ${w.level === 'High' ? 'high' : ''}">
      <strong>${w.start} \u2013 ${w.end}</strong><span>${w.level} risk \u00b7 peak ${w.peak}% \u00b7 avg ${w.average}%</span></div>`).join('')
      : '<p class="empty">No interval reaches the 30% risk threshold.</p>';
  }

  function renderCompare(rows, selected) {
    $('compare-table').innerHTML = `<table><tr><th>Strategy</th><th>Scheduled</th><th>Warnings</th><th>Peak</th><th>Exposure</th></tr>
      ${rows.map((r) => `<tr class="${r.strategy === selected ? 'selected' : ''}"><td>${esc(r.strategy)}</td>
      <td>${r.scheduled}/${r.total}</td><td>${r.riskWarnings}</td><td class="nw">${r.peakLoad} W</td><td>${r.exposure.toFixed(2)}</td></tr>`).join('')}</table>`;
    Charts.compare($('compare-chart'), rows, selected, state.lastPlan.summary.maxLoad || 2500);
  }

  function renderSchedule(rows) {
    const sorted = [...rows].sort((a, b) => (a.StartTime || '99').localeCompare(b.StartTime || '99'));
    $('schedule').innerHTML = `<table><tr><th>Time</th><th>Appliance</th><th>Type</th><th>Load</th><th>Status</th><th>Why</th></tr>
      ${sorted.map((r) => `<tr><td class="nw">${r.StartTime ? `${r.StartTime}\u2013${r.EndTime}` : '\u2014'}</td><td><b>${esc(r.Appliance)}</b></td>
      <td>${esc(r.Category)}</td><td class="nw">${esc(r.PowerWatts)} W</td><td>${tag(r.Status)}</td><td class="why">${esc(r.Explanation)}</td></tr>`).join('')}</table>`;
  }

  function renderZones(zones) {
    $('zones-table').innerHTML = zones.length ? `<table><tr><th>Zone</th><th>Records</th><th>Days</th><th>h/day</th><th>Busiest</th></tr>
      ${zones.map((z) => `<tr class="${z.zoneId === $('zone').value ? 'selected' : ''}"><td>Zone ${esc(z.zoneId)} \u2013 ${esc(z.zoneName)}</td>
      <td>${z.records}</td><td>${z.observedDays}</td><td>${z.avgHoursPerDay.toFixed(2)}</td><td class="nw">${esc(z.busiestHour || '\u2014')}</td></tr>`).join('')}</table>`
      : '<p class="empty">No zones loaded.</p>';
  }

  function renderValidation(v) {
    if (v.clean) { $('validation').innerHTML = '<p><span class="tag ok">All CSV records passed validation</span></p>'; return; }
    $('validation').innerHTML = `<p><span class="tag bad">${v.errors} error(s)</span> <span class="tag warn">${v.warnings} warning(s)</span>
      Invalid records were excluded.</p>${v.issues.map((i) => `<div class="issue"><span class="tag ${i.severity === 'error' ? 'bad' : 'warn'}">${i.severity}</span>
      <b>${esc(i.file)}${i.line ? ` line ${i.line}` : ''}</b>: ${esc(i.message)}</div>`).join('')}`;
  }

  function renderMap() {
    if (state.geo) Charts.map($('map'), state.geo, state.zones, $('zone').value, (id) => {
      if ([...$('zone').options].some((o) => o.value === id)) { $('zone').value = id; generate(); }
    });
  }

  async function loadZones() {
    const z = await api('/api/zones', { data: $('data-set').value });
    state.zones = z.zones;
    const prev = $('zone').value;
    $('zone').innerHTML = z.zones.map((x) => `<option value="${esc(x.zoneId)}">Zone ${esc(x.zoneId)} \u2013 ${esc(x.zoneName)}</option>`).join('');
    if (z.zones.some((x) => x.zoneId === prev)) $('zone').value = prev;
    renderZones(z.zones); renderValidation(z.validation); renderMap();
    if (z.error) alertBox(z.error);
  }

  async function generate() {
    const btn = $('generate'); btn.disabled = true; btn.textContent = 'Running C++ engine\u2026'; alertBox('');
    try {
      const params = { data: $('data-set').value, zone: $('zone').value, model: $('model').value,
        strategy: $('strategy').value, maxLoad: $('max-load').value };
      if (params.model === 'fixed') params.feeder = $('feeder').value.trim();
      const p = await api('/api/plan', params);
      state.lastPlan = p;
      $('command').textContent = `$ ${p.command}`;
      $('stdout').textContent = p.stdout;
      renderValidation(p.validation); renderZones(state.zones); renderMap();
      if (p.error) { alertBox(p.error); return; }
      const h = p.header;
      $('plan-meta').textContent = `${h.zone} \u00b7 ${h.model} \u00b7 ${h.strategy} \u00b7 ${h.dataBasis || ''}`;
      renderKpis(p);
      Charts.gantt($('gantt'), p.schedule, p.timeline.riskLevels);
      Charts.load($('load'), p.timeline.hours, p.summary.maxLoad || Number(params.maxLoad));
      renderWindows(p.windows);
      renderCompare(p.comparison, h.strategy);
      renderSchedule(p.schedule);
    } catch (e) {
      alertBox(e.message);
    } finally {
      btn.disabled = false; btn.textContent = 'Generate plan';
    }
  }

  async function init() {
    try {
      const st = await api('/api/status');
      $('engine-status').textContent = st.binary ? 'C++ engine ready' : 'Engine not built';
      $('engine-status').className = `pill ${st.binary ? 'pill-ok' : 'pill-bad'}`;
      $('data-set').innerHTML = st.dataSets.map((d) => `<option value="${d.id}">${esc(d.label)}</option>`).join('');
      if (!st.binary) { alertBox('build/voltguard was not found. Build it first: cmake -S . -B build && cmake --build build'); return; }
      state.geo = await api('/api/geo');
      await loadZones();
      if ($('zone').value) await generate();
    } catch (e) { alertBox(e.message); }
  }

  $('generate').addEventListener('click', generate);
  $('model').addEventListener('change', () => $('feeder-row').classList.toggle('hidden', $('model').value !== 'fixed'));
  $('data-set').addEventListener('change', async () => { try { await loadZones(); await generate(); } catch (e) { alertBox(e.message); } });
  $('zone').addEventListener('change', generate);
  init();
})();
