// Resolve an already-installed CLI; never invoke npx or install anything.
import { existsSync } from 'node:fs';
import path from 'node:path';
import { spawn, spawnSync } from 'node:child_process';
import readline from 'node:readline';

export function cliCommand(args) {
  if (process.env.CODEX_CLI) return [process.env.CODEX_CLI, args];
  if (process.platform === 'win32') {
    for (const directory of (process.env.PATH ?? '').split(path.delimiter)) {
      const js = path.join(directory, 'node_modules/@openai/codex/bin/codex.js');
      if (existsSync(js)) return [process.execPath, [js, ...args]];
      const exe = path.join(directory, 'codex.exe');
      if (existsSync(exe)) return [exe, args];
    }
    throw new Error('Installed CLI not found; set CODEX_CLI to codex.exe.');
  }
  return ['codex', args];
}

export function runCli(args) {
  const [command, commandArgs] = cliCommand(args);
  const result = spawnSync(command, commandArgs, { encoding: 'utf8', windowsHide: true });
  if (result.error) throw result.error;
  if (result.status !== 0) throw new Error(`CLI failed (${result.status}); inspect local stderr, not credentials.`);
  return result.stdout;
}

export async function connect() {
  const [command, args] = cliCommand(['app-server', '--stdio']);
  const child = spawn(command, args, { stdio: ['pipe', 'pipe', 'pipe'], windowsHide: true });
  const pending = new Map();
  let id = 0;
  // Diagnostics may contain local paths; don't print or persist them here.
  child.stderr.resume();
  const lines = readline.createInterface({ input: child.stdout });
  lines.on('line', line => {
    let response;
    try { response = JSON.parse(line); } catch { return; }
    if (!pending.has(response.id)) return;
    const request = pending.get(response.id);
    pending.delete(response.id);
    clearTimeout(request.timer);
    response.error ? request.reject(new Error(JSON.stringify(response.error))) : request.resolve(response.result);
  });
  const request = (method, params) => new Promise((resolve, reject) => {
    const requestId = ++id;
    const timer = setTimeout(() => { pending.delete(requestId); reject(new Error(`${method} timed out`)); }, 20000);
    pending.set(requestId, { resolve, reject, timer });
    child.stdin.write(JSON.stringify({ id: requestId, method, params }) + '\n');
  });
  child.on('error', error => {
    for (const item of pending.values()) { clearTimeout(item.timer); item.reject(error); }
    pending.clear();
  });
  child.on('exit', () => {
    for (const item of pending.values()) { clearTimeout(item.timer); item.reject(new Error('CLI process exited')); }
    pending.clear();
  });
  const initialized = await request('initialize', { clientInfo: {
    name: 'painterly-m1-verifier', title: 'M1 local verification', version: '1.0.0',
  }, capabilities: { experimentalApi: true } });
  child.stdin.write(JSON.stringify({ method: 'initialized', params: {} }) + '\n');
  return { request, initialized, close() { child.stdin.end(); lines.close(); child.kill(); } };
}
