import assert from 'node:assert/strict';
import { mkdirSync, readFileSync, writeFileSync, copyFileSync } from 'node:fs';
import { spawnSync } from 'node:child_process';
import path from 'node:path';
import { PNG } from 'pngjs';
import { replay, loadReference, defaultReference, newRun } from './workflow.mjs';
import { decode, whiteComposite, compareImages } from './compare.mjs';
import { sha256 } from './browser.mjs';

const directory = process.argv[2] ?? defaultReference;
const output = process.argv[3] ?? newRun('checks');
mkdirSync(output, { recursive: true });
const results = [];
const files = ['manifest.json', 'strokes.json', 'reference.png'];
const hashes = () => Object.fromEntries(files.map(file => [file, sha256(readFileSync(path.join(directory, file)))]));
const before = hashes();
function cli(name, args, expected) {
  const command = [path.resolve('scripts/reference/compare.mjs'), ...args];
  const result = spawnSync(process.execPath, command, { encoding: 'utf8' });
  if (result.error) throw result.error;
  writeFileSync(path.join(output, name + '.log.txt'), result.stdout + result.stderr, { flag: 'wx' });
  assert.equal(result.status, expected, `${name}: ${result.stdout} ${result.stderr}`);
  results.push({ name, expectedExit: expected, actualExit: result.status, verdict: 'PASS' });
}
try {
  const positive = await replay(directory, path.join(output, 'fresh-replay'));
  assert.equal(positive.verdict, 'PASS');
  assert.equal(positive.rawDifferentPixels, 0); assert.equal(positive.samplerCalls, 0);
  results.push({ name: 'fresh-process-exact-replay', verdict: 'PASS', ssim: positive.ssim, psnrInfinite: positive.psnrInfinite });
  const reference = path.join(directory, 'reference.png');
  const image = decode(reference);
  const inverted = whiteComposite(image);
  for (let i = 0; i < inverted.data.length; i += 4) {
    for (let c = 0; c < 3; c++) inverted.data[i + c] = 255 - inverted.data[i + c];
  }
  const bad = path.join(output, 'corrupted-candidate.png');
  writeFileSync(bad, PNG.sync.write({ ...inverted, data: Buffer.from(inverted.data) }), { flag: 'wx' });
  // No --exact here: this failure must come from the SSIM >= .95 gate alone.
  cli('ssim-corruption-rejected', [reference, bad, path.join(output, 'corruption')], 1);
  const corruption = JSON.parse(readFileSync(path.join(output, 'corruption/metrics.json')));
  assert(corruption.ssim < 0.95); assert.equal(corruption.exactRgbaRequired, false);
  results.at(-1).ssim = corruption.ssim;
  const small = new PNG({ width: 11, height: 11 }); small.data.fill(255);
  const wrongSize = path.join(output, 'wrong-size.png');
  writeFileSync(wrongSize, PNG.sync.write(small), { flag: 'wx' });
  cli('resolution-mismatch', [reference, wrongSize, path.join(output, 'size-error')], 2);
  cli('missing-candidate', [reference, path.join(output, 'missing.png'), path.join(output, 'missing-error')], 2);
  cli('missing-reference', [path.join(output, 'missing.png'), reference, path.join(output, 'missing-reference-error')], 2);
  const malformed = path.join(output, 'not-a-png.png');
  writeFileSync(malformed, 'invalid PNG', { flag: 'wx' });
  cli('malformed-png', [reference, malformed, path.join(output, 'decode-error')], 2);
  cli('reference-output-protected', [reference, reference, directory], 2);
  const create = spawnSync(process.execPath, ['scripts/reference/capture.mjs', 'create', directory], { encoding: 'utf8' });
  assert.equal(create.status, 2); assert.match(create.stderr, /already exists/);
  results.push({ name: 'reference-recreation-refused', verdict: 'PASS', actualExit: create.status });
  const fixture = path.join(output, 'changed-input'); mkdirSync(fixture);
  for (const file of files) copyFileSync(path.join(directory, file), path.join(fixture, file));
  const changed = JSON.parse(readFileSync(path.join(fixture, 'strokes.json')));
  changed.layers[0].positions[0][0] += 0.01;
  writeFileSync(path.join(fixture, 'strokes.json'), JSON.stringify(changed));
  assert.throws(() => loadReference(fixture), /dataset checksum mismatch/);
  results.push({ name: 'changed-stroke-input-rejected', verdict: 'PASS' });
  const black = new PNG({ width: 16, height: 16 });
  const white = new PNG({ width: 16, height: 16 });
  for (let i = 0; i < black.data.length; i += 4) { black.data[i + 3] = 255; white.data.fill(255, i, i + 4); }
  const equal = compareImages(white, white, true).metrics;
  assert.equal(equal.ssim, 1); assert.equal(equal.mse, 0); assert.equal(equal.psnrInfinite, true);
  const opposite = compareImages(black, white).metrics;
  assert.equal(opposite.mse, 65025); assert.equal(opposite.psnrDb, 0);
  assert(Math.abs(opposite.ssim - 0.0000999900009999) < 1e-8);
  results.push({ name: 'metric-known-images', verdict: 'PASS' });
  assert.deepEqual(hashes(), before);
  results.push({ name: 'reference-files-unchanged', verdict: 'PASS', hashes: before });
  const summary = { verdict: 'PASS', output, results };
  writeFileSync(path.join(output, 'checks.json'), JSON.stringify(summary, null, 2) + '\n', { flag: 'wx' });
  console.log(JSON.stringify(summary, null, 2));
} catch (error) {
  writeFileSync(path.join(output, 'failure.json'), JSON.stringify({ verdict: 'FAIL', error: error.message, results }, null, 2) + '\n', { flag: 'wx' });
  console.error(error); process.exitCode = 1;
}
