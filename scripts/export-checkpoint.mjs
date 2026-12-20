// Preserve raw app-server history responses locally, without printing their text.
import { mkdirSync, writeFileSync, appendFileSync, readFileSync } from 'node:fs';
import { createHash } from 'node:crypto';
import path from 'node:path';
import { connect } from './codex-process.mjs';

const threadId = process.argv[2];
if (!/^[0-9a-f]{8}(?:-[0-9a-f]{4}){3}-[0-9a-f]{12}$/i.test(threadId ?? '')) throw new Error('Supply the specific Checkpoint 1 thread UUID.');
const directory = path.resolve('.m1-private/checkpoint1');
mkdirSync(directory, { recursive: true, mode: 0o700 });
const destination = path.join(directory, `thread-${threadId}-${Date.now()}.raw.jsonl`);
const client = await connect();
try {
  const metadata = await client.request('thread/read', { threadId, includeTurns: false });
  writeFileSync(destination, JSON.stringify({ method: 'thread/read', result: metadata }) + '\n', { mode: 0o600 });
  let cursor;
  let pages = 0;
  let items = 0;
  do {
    const result = await client.request('thread/items/list', {
      threadId, limit: 100, sortDirection: 'asc', ...(cursor ? { cursor } : {}),
    });
    appendFileSync(destination, JSON.stringify({ method: 'thread/items/list', result }) + '\n');
    items += result.data.length;
    pages++;
    cursor = result.nextCursor;
  } while (cursor);
  const manifest = { threadId, pages, items, capturedAt: new Date().toISOString(),
    format: 'Unmodified JSON response values from paginated app-server history; not an original rollout file.',
    completeThroughSnapshot: true, sha256: createHash('sha256').update(readFileSync(destination)).digest('hex') };
  writeFileSync(destination + '.manifest.json', JSON.stringify(manifest, null, 2) + '\n', { mode: 0o600 });
  console.log(`Preserved ${items} history items in ${pages} pages: ${path.relative(process.cwd(), destination)}`);
} finally { client.close(); }
