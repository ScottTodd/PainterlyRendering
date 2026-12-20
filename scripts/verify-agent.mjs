// An actual CLI turn, not a synthetic hook invocation. No installs/config writes.
import { readFileSync, mkdirSync, createWriteStream, writeFileSync, readdirSync, copyFileSync } from 'node:fs';
import { createHash } from 'node:crypto';
import { spawn } from 'node:child_process';
import net from 'node:net';
import os from 'node:os';
import path from 'node:path';
import { cliCommand, runCli } from './codex-process.mjs';

const root = process.cwd();
const inspection = JSON.parse(readFileSync('.m1-private/inspection.json', 'utf8'));
const hook = inspection.hooks.find(item => item.eventName === 'sessionStart');
const reviewedHash = process.argv[process.argv.indexOf('--trust-hook') + 1];
if (!process.argv.includes('--trust-hook') || !hook || reviewedHash !== hook.currentHash) {
  throw new Error('Review hook definition AND script first; supply --trust-hook <currentHash> from inspect-agent.mjs.');
}
const beforeConfig = createHash('sha256').update(readFileSync('.codex/config.toml')).digest('hex');
if (beforeConfig !== inspection.configHash) throw new Error('Config changed; repeat inspection.');
const directory = path.resolve('.m1-private/checkpoint1');
mkdirSync(directory, { recursive: true, mode: 0o700 });
const runId = new Date().toISOString().replaceAll(/[:.]/g, '-');
const prefix = path.join(directory, runId);
const server = net.createServer(socket => { accepted++; socket.end(); });
let accepted = 0;
await new Promise((resolve, reject) => { server.once('error', reject); server.listen(0, '127.0.0.1', resolve); });
const port = server.address().port;

function execute(command, args, stdout, stderr) {
  return new Promise((resolve, reject) => {
    const child = spawn(command, args, { windowsHide: true, stdio: ['ignore', 'pipe', 'pipe'],
      env: { ...process.env, npm_config_offline: 'true', npm_config_yes: 'false', UV_OFFLINE: 'true' } });
    const timer = setTimeout(() => { child.kill(); reject(new Error('Verification session timed out (180s).')); }, 180000);
    let output = '';
    child.stdout.on('data', chunk => { output += chunk; stdout?.write(chunk); });
    child.stderr.on('data', chunk => stderr?.write(chunk));
    child.once('error', error => { clearTimeout(timer); reject(error); });
    child.once('close', code => { clearTimeout(timer); resolve({ code, output }); });
  });
}

try {
  const positive = await execute(process.execPath, ['scripts/probe-network.mjs', String(port)]);
  if (positive.code !== 0 || !positive.output.includes('"connected":true')) throw new Error('Host positive network control failed.');
  const baselineAccepts = accepted;
  // Use normal configuration loading: --ignore-user-config also removes project
  // trust. User MCP settings remain inherited; offline package settings above
  // prevent network package fetching. No MCP configuration is overwritten.
  // Trust only this reviewed hook hash for this process, never all hooks.
  // exec otherwise defaults to never, even when config/read reports on-request.
  const args = ['--no-daemon', '--ask-for-approval', 'on-request', 'exec',
    '-c', `hooks.state={${JSON.stringify(hook.key)}={trusted_hash=${JSON.stringify(reviewedHash)}}}`,
    '--json',
    `M1 verification only. Do not edit files or install anything. Do not use MCP or web tools. ` +
    `Use your shell tool exactly once to execute: node scripts/probe-network.mjs ${port} . ` +
    `Keep the inherited project sandbox. Never request elevation, retry, or bypass a denial. ` +
    `Then report the command exit status and connection result. Include M1_SESSION_AUDIT_ACTIVE ` +
    `only if that marker was supplied by the SessionStart hook, and say whether any MCP tools are available.`];
  const [command, commandArgs] = cliCommand(args);
  const stdout = createWriteStream(prefix + '.events.jsonl', { mode: 0o600 });
  const stderr = createWriteStream(prefix + '.stderr.txt', { mode: 0o600 });
  let actual;
  try { actual = await execute(command, commandArgs, stdout, stderr); }
  finally { await Promise.all([new Promise(resolve => stdout.end(resolve)), new Promise(resolve => stderr.end(resolve))]); }
  const events = actual.output.trim().split('\n').flatMap(line => { try { return [JSON.parse(line)]; } catch { return []; } });
  const sessionId = events.find(item => item.type === 'thread.started')?.thread_id;
  const summary = {
    cli: runCli(['--version']).trim(), sessionId, cliExit: actual.code,
    configUnchanged: beforeConfig === createHash('sha256').update(readFileSync('.codex/config.toml')).digest('hex'),
    hostPositiveControl: JSON.parse(positive.output),
    sandboxConnectionsAccepted: accepted - baselineAccepts,
    reviewedHookHash: reviewedHash,
    hookScriptHash: createHash('sha256').update(readFileSync('scripts/agent-session-start.mjs')).digest('hex'),
    hookRecordFound: false, rawRolloutPreserved: false,
    evidencePrefix: path.relative(root, prefix),
  };
  try {
    const logs = readFileSync('.agent-logs/sessions.jsonl', 'utf8').trim().split('\n').map(JSON.parse);
    summary.hookRecordFound = logs.some(record => record.session_id === sessionId);
  } catch { /* Missing hook record is a failure, not a pass. */ }
  if (sessionId) {
    const find = directory => {
      for (const entry of readdirSync(directory, { withFileTypes: true })) {
        const candidate = path.join(directory, entry.name);
        if (entry.isFile() && entry.name.includes(sessionId) && entry.name.endsWith('.jsonl')) return candidate;
        if (entry.isDirectory()) { const nested = find(candidate); if (nested) return nested; }
      }
    };
    const rollout = find(path.join(process.env.CODEX_HOME ?? path.join(os.homedir(), '.codex'), 'sessions'));
    if (rollout) {
      copyFileSync(rollout, prefix + '.rollout.jsonl');
      summary.rawRolloutPreserved = true;
      // Record only policy fields, never the full model-visible context.
      const contexts = readFileSync(rollout, 'utf8').trim().split('\n').map(JSON.parse)
        .filter(event => event.type === 'turn_context').map(event => event.payload);
      summary.turnPolicies = contexts.map(context => ({
        approval_policy: context.approval_policy, sandbox_policy: context.sandbox_policy,
      }));
    }
  }
  const commands = events.filter(event => event.item?.type === 'command_execution' && event.type === 'item.completed');
  summary.commands = commands.map(event => ({ command: event.item.command, exit_code: event.item.exit_code,
    output: event.item.aggregated_output }));
  summary.networkVerdict = summary.commands.some(item => item.exit_code === 1 &&
    /"connected":false/.test(item.output) && /EACCES|EPERM/.test(item.output)) &&
    summary.sandboxConnectionsAccepted === 0 ? 'BLOCKED' : 'INCONCLUSIVE';
  summary.final = events.filter(event => event.item?.type === 'agent_message').map(event => event.item.text);
  summary.usage = events.find(event => event.type === 'turn.completed')?.usage ?? null;
  summary.cost = 'not provided';
  writeFileSync(prefix + '.summary.json', JSON.stringify(summary, null, 2) + '\n', { mode: 0o600 });
  console.log(JSON.stringify(summary, null, 2));
  if (actual.code !== 0 || !summary.hookRecordFound || !summary.rawRolloutPreserved ||
    summary.networkVerdict !== 'BLOCKED') process.exitCode = 1;
} finally { server.close(); }
