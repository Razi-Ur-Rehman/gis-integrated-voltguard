'use strict';
/**
 * VoltGuard dashboard server. No npm packages needed: `node dashboard/server.js`.
 * Serves the web page and a small JSON API that runs the C++ program.
 */
const http = require('http');
const fs = require('fs');
const path = require('path');
const engine = require('./lib/engine');
const parse = require('./lib/parse');

const PORT = Number(process.env.PORT) || 8080;
const HOST = process.env.HOST || '127.0.0.1';
const PUBLIC = path.join(__dirname, 'public');
const TYPES = { '.html': 'text/html; charset=utf-8', '.css': 'text/css; charset=utf-8',
  '.js': 'text/javascript; charset=utf-8', '.svg': 'image/svg+xml', '.json': 'application/json' };

function send(res, status, body, type = 'application/json; charset=utf-8') {
  res.writeHead(status, { 'Content-Type': type, 'Cache-Control': 'no-store', 'X-Content-Type-Options': 'nosniff' });
  res.end(typeof body === 'string' || Buffer.isBuffer(body) ? body : JSON.stringify(body));
}

async function zones(q) {
  const p = engine.validate(q);
  const r = await engine.run(['--data', engine.DATA_SETS[p.dataSet].dir, '--list-zones']);
  return { command: r.command, exitCode: r.exitCode,
    error: r.spawnError || (r.exitCode ? parse.errorMessage(r.stdout, r.stderr) : null),
    validation: parse.validation(r.stdout), zones: parse.zoneSummaries(r.stdout), stdout: r.stdout };
}

async function plan(q) {
  const p = engine.validate(q);
  if (!p.zone) throw new engine.InputError('Select a zone');
  const dir = engine.DATA_SETS[p.dataSet].dir;
  const file = engine.tempScheduleName();
  const args = ['--data', dir, '--zone', p.zone, '--model', p.model, '--strategy', p.strategy, '--compare',
    '--output', file];
  if (p.maxLoad) args.push('--max-load', p.maxLoad);
  if (p.feeder) args.push('--feeder', p.feeder);
  const r = await engine.run(args);
  const csvPath = path.join(dir, file);
  let schedule = [];
  if (fs.existsSync(csvPath)) {
    schedule = parse.parseCsv(fs.readFileSync(csvPath, 'utf8'));
    fs.unlinkSync(csvPath);
  }
  const display = r.command.replace(dir, path.relative(engine.ROOT, dir).split(path.sep).join('/'))
    .replace(` --output ${file}`, '');
  return { command: display, exitCode: r.exitCode,
    error: r.spawnError || (r.exitCode === 1 || r.exitCode === 3 ? parse.errorMessage(r.stdout, r.stderr) : null),
    header: parse.header(r.stdout), windows: parse.riskWindows(r.stdout), timeline: parse.timeline(r.stdout),
    summary: parse.summary(r.stdout), comparison: parse.comparison(r.stdout), validation: parse.validation(r.stdout),
    schedule, stdout: r.stdout + (r.stderr ? `\n${r.stderr}` : '') };
}

function geo() {
  const zonesGeo = JSON.parse(fs.readFileSync(path.join(engine.ROOT, 'gis', 'data', 'study_area_zones.geojson'), 'utf8'));
  const points = parse.parseCsv(fs.readFileSync(path.join(engine.ROOT, 'gis', 'data', 'outage_reports.csv'), 'utf8'))
    .map((r) => [Number(r.Longitude), Number(r.Latitude)]).filter(([x, y]) => Number.isFinite(x) && Number.isFinite(y));
  return { zones: zonesGeo, points };
}

function serveStatic(req, res, pathname) {
  const rel = pathname === '/' ? 'index.html' : pathname.slice(1);
  const file = path.normalize(path.join(PUBLIC, rel));
  if (!file.startsWith(PUBLIC + path.sep) || !fs.existsSync(file) || !fs.statSync(file).isFile()) {
    return send(res, 404, 'Not found', 'text/plain');
  }
  return send(res, 200, fs.readFileSync(file), TYPES[path.extname(file)] || 'application/octet-stream');
}

const server = http.createServer(async (req, res) => {
  const url = new URL(req.url, 'http://localhost');
  const q = Object.fromEntries(url.searchParams);
  try {
    if (req.method !== 'GET') return send(res, 405, { error: 'Method not allowed' });
    switch (url.pathname) {
      case '/api/status':
        return send(res, 200, { binary: Boolean(engine.findBinary()),
          dataSets: Object.entries(engine.DATA_SETS).map(([id, d]) => ({ id, label: d.label })) });
      case '/api/zones': return send(res, 200, await zones(q));
      case '/api/plan': return send(res, 200, await plan(q));
      case '/api/geo': return send(res, 200, geo());
      default: return serveStatic(req, res, url.pathname);
    }
  } catch (e) {
    return send(res, e instanceof engine.InputError ? 400 : 500, { error: e.message });
  }
});

if (require.main === module) {
  server.listen(PORT, HOST, () => {
    console.log(`VoltGuard dashboard running at http://${HOST === '0.0.0.0' ? 'localhost' : HOST}:${PORT}`);
    console.log(engine.findBinary() ? `Engine: ${engine.findBinary()}` : 'WARNING: build/voltguard not found. Build it first.');
  });
}

module.exports = { server, plan, zones, geo };
