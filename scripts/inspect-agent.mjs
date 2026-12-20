import { mkdirSync, writeFileSync, readFileSync } from 'node:fs';
import { createHash } from 'node:crypto';
import { connect, runCli } from './codex-process.mjs';

mkdirSync('.m1-private', { recursive: true, mode: 0o700 });
const client = await connect();
try {
  const effective = await client.request('config/read', { cwd: process.cwd(), includeLayers: true });
  const discovered = await client.request('hooks/list', { cwds: [process.cwd()] });
  const hooks = discovered.data.flatMap(entry => entry.hooks).filter(hook => hook.source === 'project');
  const servers = JSON.parse(runCli(['mcp', 'list', '--json']));
  const evidence = {
    cli: runCli(['--version']).trim(),
    effective: {
      approval_policy: effective.config.approval_policy,
      sandbox_mode: effective.config.sandbox_mode,
      sandbox_workspace_write: effective.config.sandbox_workspace_write,
    },
    origins: Object.fromEntries(Object.entries(effective.origins).filter(([key]) =>
      ['approval_policy', 'sandbox_mode', 'sandbox_workspace_write.network_access', 'features.hooks'].includes(key))),
    hooks: hooks.map(({ key, currentHash, trustStatus, eventName, command, sourcePath }) =>
      ({ key, currentHash, trustStatus, eventName, command, sourcePath })),
    mcp: servers.map(server => ({ name: server.name, enabled: server.enabled,
      runtimeVersion: 'not queried; server not started by this inspection' })),
    configHash: createHash('sha256').update(readFileSync('.codex/config.toml')).digest('hex'),
  };
  writeFileSync('.m1-private/inspection.json', JSON.stringify(evidence, null, 2) + '\n', { mode: 0o600 });
  console.log(JSON.stringify(evidence, null, 2));
} finally { client.close(); }
