'use strict';
/**
 * Runs the compiled VoltGuard C++ program. The dashboard never re-implements the
 * algorithms: every number it shows comes from this program's output.
 */
const { execFile } = require('child_process');
const fs = require('fs');
const path = require('path');

const ROOT = path.resolve(__dirname, '..', '..');

/** Data sets the dashboard may use (no arbitrary paths from the browser). */
const DATA_SETS = {
  sample: { dir: path.join(ROOT, 'data'), label: 'Sample data (data/)' },
  invalid: { dir: path.join(ROOT, 'tests', 'fixtures', 'invalid'), label: 'Broken files (tests/fixtures/invalid)' },
};
const MODELS = ['fixed', 'historical', 'weighted'];
const STRATEGIES = ['priority', 'peak', 'disruption'];

function findBinary() {
  if (process.env.VOLTGUARD_BIN) return process.env.VOLTGUARD_BIN;
  const candidates = ['voltguard', 'voltguard.exe', 'Release/voltguard.exe', 'Debug/voltguard.exe']
    .map((p) => path.join(ROOT, 'build', p));
  return candidates.find((p) => fs.existsSync(p)) || null;
}

class InputError extends Error {}

/** Validates browser input against strict whitelists before it reaches the command line. */
function validate(q) {
  const dataSet = q.data || 'sample';
  if (!DATA_SETS[dataSet]) throw new InputError('Unknown data set');
  const out = { dataSet };
  if (q.zone !== undefined) {
    if (!/^[A-Za-z0-9_-]{1,16}$/.test(q.zone)) throw new InputError('Invalid zone id');
    out.zone = q.zone;
  }
  out.model = q.model || 'weighted';
  if (!MODELS.includes(out.model)) throw new InputError('Unknown model');
  out.strategy = q.strategy || 'disruption';
  if (!STRATEGIES.includes(out.strategy)) throw new InputError('Unknown strategy');
  if (q.maxLoad) {
    if (!/^\d{3,6}$/.test(q.maxLoad)) throw new InputError('Load limit must be a whole number of watts');
    out.maxLoad = q.maxLoad;
  }
  if (q.feeder) {
    if (!/^\d{2}:\d{2},\d{1,4},\d{1,4}$/.test(q.feeder)) throw new InputError('Feeder pattern must look like 09:00,60,240');
    out.feeder = q.feeder;
  }
  return out;
}

/** Runs the binary with an argument array (no shell), so input cannot inject commands. */
function run(args) {
  const bin = findBinary();
  if (!bin) {
    return Promise.reject(new Error('VoltGuard is not built. Run: cmake -S . -B build && cmake --build build'));
  }
  return new Promise((resolve) => {
    execFile(bin, args, { cwd: ROOT, timeout: 20000, maxBuffer: 4 * 1024 * 1024 }, (err, stdout, stderr) => {
      const exitCode = err && typeof err.code === 'number' ? err.code : err ? -1 : 0;
      const spawnError = err && typeof err.code !== 'number' ? err.message : null;
      resolve({ stdout: String(stdout), stderr: String(stderr), exitCode, spawnError,
        command: ['./build/voltguard', ...args].join(' ') });
    });
  });
}

let counter = 0;
function tempScheduleName() {
  counter += 1;
  return `.dashboard-${process.pid}-${counter}.csv`;
}

module.exports = { ROOT, DATA_SETS, MODELS, STRATEGIES, findBinary, validate, run, tempScheduleName, InputError };
