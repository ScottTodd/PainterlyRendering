import { mkdirSync, writeFileSync } from 'node:fs';
import { openBrowser, environment, originalTiming, provenance } from './browser.mjs';
import { createReference, replay, interactiveSmoke, newRun } from './workflow.mjs';

const mode = process.argv[2];
if (mode !== 'baseline') {
  try {
    const directory = process.argv[3], output = process.argv[4];
    const result = mode === 'create' ? await createReference(directory) :
      mode === 'verify' ? await replay(directory, output) :
      mode === 'benchmark' ? await replay(directory, output ?? newRun('benchmark'), true) :
      mode === 'interactive' ? await interactiveSmoke(directory) : null;
    if (!result) throw new Error('Modes: baseline, create, verify, benchmark, interactive');
    console.log(JSON.stringify({ ...result,
      timing: result.timing ? { ...result.timing, raw: undefined } : undefined }, null, 2));
    process.exitCode = result.verdict === 'FAIL' ? 1 : 0;
  } catch (error) { console.error(JSON.stringify({ verdict: 'ERROR', error: error.message })); process.exitCode = 2; }
} else {
const output = process.argv[3] ?? '.m1-private/reference/original-baseline';
mkdirSync(output, { recursive: false });
const sources = provenance();
const session = await openBrowser();
try {
  const timing = await originalTiming(session.page);
  if (session.errors.length) throw new Error(session.errors.join('\n'));
  const png = await session.page.evaluate(() => document.querySelector('#glContainer canvas').toDataURL('image/png'));
  writeFileSync(output + '/original.png', Buffer.from(png.split(',')[1], 'base64'), { flag: 'wx' });
  const report = { mode, sources, environment: await environment(session), timing,
    conditions: 'Unmodified ParametersGame defaults; no interaction; fixed browser DPR=1. CPU measurement wraps whole existing animation callback, including updates/rendering/UI. Warm-up excludes asset load and initial compilation. One run; no seed; no GPU timing.' };
  writeFileSync(output + '/baseline.json', JSON.stringify(report, null, 2) + '\n', { flag: 'wx' });
  console.log(JSON.stringify({ output, ...timing, raw: undefined }, null, 2));
} finally { await session.close(); }
}
