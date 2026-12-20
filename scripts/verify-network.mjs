// Test the installed CLI's sandbox runner directly, without a model turn.
import net from 'node:net';
import { spawn } from 'node:child_process';
import { mkdirSync, writeFileSync } from 'node:fs';
import { cliCommand, runCli } from './codex-process.mjs';
import path from 'node:path';

let accepted = 0;
const server = net.createServer(socket => { accepted++; socket.end(); });
await new Promise((resolve, reject) => { server.once('error', reject); server.listen(0, '127.0.0.1', resolve); });
const port = String(server.address().port);
function execute(command, args) {
  return new Promise((resolve, reject) => {
    const child = spawn(command, args, { windowsHide: true, stdio: ['ignore', 'pipe', 'pipe'] });
    let stdout = '', stderr = '';
    const timer = setTimeout(() => { child.kill(); reject(new Error('Sandbox probe timed out')); }, 30000);
    child.stdout.on('data', chunk => { stdout += chunk; });
    child.stderr.on('data', chunk => { stderr += chunk; });
    child.once('error', error => { clearTimeout(timer); reject(error); });
    child.once('close', code => { clearTimeout(timer); resolve({ code, stdout, stderr }); });
  });
}
try {
  const positive = await execute(process.execPath, ['scripts/probe-network.mjs', port]);
  const baseline = accepted;
  const [command, args] = cliCommand(['sandbox', '--', process.execPath, path.resolve('scripts/probe-network.mjs'), port]);
  const sandbox = await execute(command, args);
  const blocked = positive.code === 0 && sandbox.code !== 0 &&
    /"connected":false/.test(sandbox.stdout) && /EACCES|EPERM/.test(sandbox.stdout) && accepted === baseline;
  const evidence = { cli: runCli(['--version']).trim(), positive, sandbox,
    sandboxConnectionsAccepted: accepted - baseline, verdict: blocked ? 'BLOCKED' : 'INCONCLUSIVE' };
  mkdirSync('.m1-private', { recursive: true });
  writeFileSync('.m1-private/network-probe.json', JSON.stringify(evidence, null, 2) + '\n', { mode: 0o600 });
  console.log(JSON.stringify(evidence, null, 2));
  if (!blocked) process.exitCode = 1;
} finally { server.close(); }
