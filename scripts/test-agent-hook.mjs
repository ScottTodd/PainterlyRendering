import assert from 'node:assert/strict';
import { mkdtempSync, mkdirSync, copyFileSync, readFileSync, existsSync } from 'node:fs';
import { spawnSync } from 'node:child_process';
import path from 'node:path';

mkdirSync('.m1-private', { recursive: true });
const root = mkdtempSync(path.resolve('.m1-private/hook-test-'));
mkdirSync(path.join(root, 'scripts'));
const script = path.join(root, 'scripts/agent-session-start.mjs');
copyFileSync('scripts/agent-session-start.mjs', script);
const sentinel = 'M1_SYNTHETIC_SECRET_DO_NOT_LOG';
const event = { hook_event_name: 'SessionStart', cwd: root,
  session_id: '00000000-0000-0000-0000-000000000001', model: 'gpt-test', source: 'startup',
  prompt: sentinel, transcript_path: sentinel, credentials: sentinel };
const run = input => spawnSync(process.execPath, [script], { input, encoding: 'utf8',
  env: { ...process.env, M1_TEST_SECRET: sentinel } });
const success = run(JSON.stringify(event));
if (success.error) throw success.error;
assert.equal(success.status, 0, success.stderr);
assert.match(success.stdout, /M1_SESSION_AUDIT_ACTIVE/);
const log = path.join(root, '.agent-logs/sessions.jsonl');
const records = () => readFileSync(log, 'utf8').trim().split('\n').map(JSON.parse);
assert.deepEqual(Object.keys(records()[0]).sort(), ['cwd', 'event', 'model', 'session_id', 'source', 'timestamp']);
assert.equal(records()[0].cwd, '.');
assert.equal(readFileSync(log, 'utf8').includes(sentinel), false);
assert.equal(run(JSON.stringify({ ...event, model: sentinel })).status, 0);
assert.equal(records()[1].model, 'unreported');
for (const input of ['not JSON', JSON.stringify({ ...event, hook_event_name: 'Stop' }),
  JSON.stringify({ ...event, cwd: path.dirname(root) }),
  JSON.stringify({ ...event, session_id: sentinel }), ' '.repeat(65537)]) {
  const result = run(input);
  assert.notEqual(result.status, 0);
  assert.equal((result.stdout + result.stderr).includes(sentinel), false);
}
assert.equal(records().length, 2);
assert.equal(existsSync(path.join(root, sentinel)), false);
console.log('PASS: valid event, metadata allowlist, synthetic secret exclusion, model sanitization, and five invalid-input cases.');
