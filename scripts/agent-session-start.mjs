// No dependencies, network, environment-variable logging or transcript reads.
import { mkdirSync, appendFileSync, realpathSync, lstatSync } from 'node:fs';
import { fileURLToPath } from 'node:url';
import path from 'node:path';

const root = realpathSync(fileURLToPath(new URL('../', import.meta.url)));
try {
  let input = '';
  for await (const chunk of process.stdin) {
    input += chunk;
    if (Buffer.byteLength(input) > 65536) throw new Error('oversize');
  }
  const event = JSON.parse(input);
  if (event.hook_event_name !== 'SessionStart') throw new Error('wrong event');
  if (realpathSync(event.cwd) !== root) throw new Error('start at repository root');
  if (!/^[0-9a-f]{8}(?:-[0-9a-f]{4}){3}-[0-9a-f]{12}$/i.test(event.session_id)) {
    throw new Error('invalid session id');
  }
  const source = ['startup', 'resume'].includes(event.source) ? event.source : 'unreported';
  const model = typeof event.model === 'string' && /^(?:gpt-|o[1-9])[a-z0-9._-]{1,64}$/.test(event.model)
    ? event.model : 'unreported';
  const directory = path.join(root, '.agent-logs');
  mkdirSync(directory, { recursive: true, mode: 0o700 });
  // Refuse redirection through an existing directory link/junction.
  if (realpathSync(directory) !== directory) throw new Error('linked audit directory');
  const log = path.join(directory, 'sessions.jsonl');
  try { if (lstatSync(log).isSymbolicLink()) throw new Error('linked audit file'); }
  catch (error) { if (error.code !== 'ENOENT') throw error; }
  appendFileSync(log, JSON.stringify({
    timestamp: new Date().toISOString(), event: 'SessionStart',
    session_id: event.session_id, cwd: '.', model, source,
  }) + '\n', { mode: 0o600 });
  console.log(JSON.stringify({ hookSpecificOutput: {
    hookEventName: 'SessionStart',
    additionalContext: 'M1_SESSION_AUDIT_ACTIVE: metadata recorded locally. Read SPEC.md and AGENTS.md; private evidence must not be published.',
  } }));
} catch {
  // Do not echo malformed payloads, paths, prompts or exception details.
  console.error('M1 session audit failed: invalid event, root directory, or log destination.');
  process.exitCode = 1;
}
