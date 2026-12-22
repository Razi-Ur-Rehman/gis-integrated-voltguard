'use strict';
/**
 * Turns the text printed by the C++ ScheduleRenderer into JSON.
 * The patterns follow src/presentation/ScheduleRenderer.cpp exactly.
 */

/** RFC-4180 style CSV parser (quoted fields, escaped quotes, CRLF). */
function parseCsv(text) {
  const rows = [];
  let row = [];
  let field = '';
  let quoted = false;
  for (let i = 0; i < text.length; i += 1) {
    const c = text[i];
    if (quoted) {
      if (c === '"' && text[i + 1] === '"') { field += '"'; i += 1; }
      else if (c === '"') quoted = false;
      else field += c;
    } else if (c === '"') quoted = true;
    else if (c === ',') { row.push(field); field = ''; }
    else if (c === '\n' || c === '\r') {
      if (c === '\r' && text[i + 1] === '\n') i += 1;
      row.push(field); field = '';
      if (row.length > 1 || row[0] !== '') rows.push(row);
      row = [];
    } else field += c;
  }
  if (field !== '' || row.length) { row.push(field); rows.push(row); }
  const lines = rows.filter((r) => !(r[0] || '').startsWith('#'));
  if (!lines.length) return [];
  const header = lines[0].map((h) => h.replace(/^\uFEFF/, '').trim());
  return lines.slice(1).map((r) => Object.fromEntries(header.map((h, i) => [h, (r[i] || '').trim()])));
}

function validation(stdout) {
  const v = { clean: /\[v\] All CSV records passed validation/.test(stdout), errors: 0, warnings: 0, issues: [] };
  const m = stdout.match(/\[!\] Data validation: (\d+) error\(s\), (\d+) warning\(s\)/);
  if (m) { v.errors = Number(m[1]); v.warnings = Number(m[2]); }
  const re = /^\s{4}\[(ERROR|WARNING)\]\s+(.+?)(?: line (\d+))?: (.+)$/gm;
  let x;
  while ((x = re.exec(stdout))) {
    v.issues.push({ severity: x[1].toLowerCase(), file: x[2], line: x[3] ? Number(x[3]) : null, message: x[4] });
  }
  return v;
}

function zoneSummaries(stdout) {
  const out = [];
  const re = /^Zone (\S+) - (.+?)\s*\| (\d+)\s*\| (\d+)\s*\| ([\d.]+)\s*\| (.+)$/gm;
  let x;
  while ((x = re.exec(stdout))) {
    out.push({ zoneId: x[1], zoneName: x[2].trim(), records: Number(x[3]), observedDays: Number(x[4]),
      avgHoursPerDay: Number(x[5]), busiestHour: x[6].trim() === '-' ? null : x[6].trim() });
  }
  return out;
}

function header(stdout) {
  const get = (label) => {
    const m = stdout.match(new RegExp(`^${label}\\s*: (.+)$`, 'm'));
    return m ? m[1].trim() : null;
  };
  return { zone: get('Geographical Zone'), maxLoad: parseInt(get('Household Max Load Limit') || '0', 10),
    model: get('Prediction Model'), strategy: get('Optimization Strategy'), dataBasis: get('Data Basis') };
}

function riskWindows(stdout) {
  const out = [];
  const re = /^\s{4}- (\d\d:\d\d) - (\d\d:\d\d)\s+\((High|Moderate|Low) risk: peak (\d+)%, average (\d+)%\)/gm;
  let x;
  while ((x = re.exec(stdout))) {
    out.push({ start: x[1], end: x[2], level: x[3], peak: Number(x[4]), average: Number(x[5]) });
  }
  return out;
}

/** 24-hour timeline: 4 risk symbols per hour, peak load and running appliances. */
function timeline(stdout) {
  const levels = { ' ': 0, '.': 1, o: 2, X: 3 };
  const slots = [];
  const hours = [];
  const re = /^(\d\d):00 \| (.{4}) \|\s+(\d+) W \| .{20} \| (.*)$/gm;
  let x;
  while ((x = re.exec(stdout))) {
    for (const ch of x[2]) slots.push(levels[ch] ?? 0);
    hours.push({ hour: Number(x[1]), peakLoad: Number(x[3]), running: x[4].trim() === '-' ? [] : x[4].split(', ') });
  }
  return { riskLevels: slots.length === 96 ? slots : [], hours };
}

function summary(stdout) {
  const a = stdout.match(/Summary: (\d+) of (\d+) tasks scheduled, (\d+) unscheduled, (\d+) with outage-risk warning/);
  const b = stdout.match(/Peak simultaneous load (\d+) W of (\d+) W; total outage-risk exposure ([\d.]+) risk-hours/);
  return { scheduled: a ? Number(a[1]) : null, total: a ? Number(a[2]) : null, unscheduled: a ? Number(a[3]) : null,
    riskWarnings: a ? Number(a[4]) : null, peakLoad: b ? Number(b[1]) : null, maxLoad: b ? Number(b[2]) : null,
    exposure: b ? Number(b[3]) : null, auditPassed: /\[v\] Hard-constraint audit passed/.test(stdout) };
}

function comparison(stdout) {
  const i = stdout.indexOf('STRATEGY COMPARISON');
  if (i < 0) return [];
  const out = [];
  const re = /^(.+?)\s*\| (\d+)\/(\d+)\s*\| (\d+)\s*\| (\d+)\s*\| (\d+) W\s*\| ([\d.]+) risk-hours$/gm;
  let x;
  const text = stdout.slice(i);
  while ((x = re.exec(text))) {
    out.push({ strategy: x[1].trim(), scheduled: Number(x[2]), total: Number(x[3]), unscheduled: Number(x[4]),
      riskWarnings: Number(x[5]), peakLoad: Number(x[6]), exposure: Number(x[7]) });
  }
  return out;
}

function errorMessage(stdout, stderr) {
  const m = `${stderr}\n${stdout}`.match(/\[x\] (.+)/);
  return m ? m[1].trim() : null;
}

module.exports = { parseCsv, validation, zoneSummaries, header, riskWindows, timeline, summary, comparison,
  errorMessage };
