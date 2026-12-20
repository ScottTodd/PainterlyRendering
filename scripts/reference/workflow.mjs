import assert from 'node:assert/strict';
import { mkdirSync, writeFileSync, readFileSync, existsSync } from 'node:fs';
import path from 'node:path';
import { openBrowser, environment, originalTiming, provenance, sha256, statistics } from './browser.mjs';
import { compareFiles, compareImages } from './compare.mjs';
import { PNG } from 'pngjs';

export const defaultReference = 'references/sphere-v1';
export const newRun = label => path.join('artifacts/reference', `${label}-${Date.now()}`);
function safeOutput(directory) {
  const resolved = path.resolve(directory), relative = path.relative(process.cwd(), resolved);
  if (!relative || relative.startsWith('..') || path.isAbsolute(relative)) throw new Error('Output must be inside this workspace.');
  return resolved;
}
function saveJson(file, value) { writeFileSync(file, JSON.stringify(value, null, 2) + '\n', { flag: 'wx' }); }
function assertCapture(png) {
  const image = PNG.sync.read(png);
  assert.equal(image.width, 1000); assert.equal(image.height, 500);
  const colours = new Set();
  for (let i = 0; i < image.data.length; i += 4) {
    if (image.data[i + 3] > 0) colours.add(`${image.data[i]},${image.data[i + 1]},${image.data[i + 2]}`);
  }
  const metrics = compareImages(image, image, true).metrics;
  assert(metrics.referenceNonWhitePixels > 25000 && metrics.referenceNonWhitePixels < 450000, 'Blank/full-frame capture');
  assert(colours.size >= 16, 'Incomplete or flat capture');
  return { nonWhitePixels: metrics.referenceNonWhitePixels, distinctVisibleRgb: colours.size };
}
async function referenceBrowser(data) {
  const session = await openBrowser('?reference=1');
  try {
    await session.page.waitForFunction(() => window.__reference, null, { timeout: 30000 });
    const state = await Promise.race([
      session.page.evaluate(data => window.__reference.initialize(data), data ?? null),
      new Promise((_, reject) => { const timer = setTimeout(() => reject(new Error('Reference asset/uniform readiness timeout')), 30000); timer.unref(); }),
    ]);
    assert.equal(state.samplerCalls, data ? 0 : 1, 'Import must not invoke the random sampler');
    assert.equal(state.strokeCount, 500);
    assert.deepEqual(state.depthTarget, [1000, 500]);
    assert.equal(state.strokeSizePixels, 150);
    if (session.errors.length) throw new Error(session.errors.join('\n'));
    return { ...session, state };
  } catch (error) { await session.close(); throw new Error(`${error.message}; ${session.errors.join('; ')}`); }
}
export async function createReference(directory = defaultReference) {
  directory = safeOutput(directory);
  if (existsSync(directory)) throw new Error('Reference destination already exists; choose a NEW directory. Overwrite is forbidden.');
  const sources = provenance();
  const session = await referenceBrowser();
  try {
    const core = await session.page.evaluate(() => window.__reference.exportData());
    const data = { ...core, assets: sources.assets };
    const dataBytes = Buffer.from(JSON.stringify(data, null, 2) + '\n');
    const url = await session.page.evaluate(() => window.__reference.capture());
    if (session.errors.length) throw new Error(session.errors.join('\n'));
    const png = Buffer.from(url.split(',')[1], 'base64');
    const checks = assertCapture(png);
    const metadata = { format: 'painterly-reference', version: 1, createdAt: new Date().toISOString(), sources,
      datasetSha256: sha256(dataBytes), referencePngSha256: sha256(png),
      environment: await environment(session), state: session.state, captureChecks: checks,
      note: 'One random original-sampler realization, frozen in ordered data. No claim of regeneration from a seed.' };
    mkdirSync(path.dirname(directory), { recursive: true });
    mkdirSync(directory);
    writeFileSync(path.join(directory, 'strokes.json'), dataBytes, { flag: 'wx' });
    writeFileSync(path.join(directory, 'reference.png'), png, { flag: 'wx' });
    saveJson(path.join(directory, 'manifest.json'), metadata);
    return { verdict: 'CREATED', directory: path.relative(process.cwd(), directory), ...checks };
  } finally { await session.close(); }
}
export function loadReference(directory = defaultReference) {
  const manifest = JSON.parse(readFileSync(path.join(directory, 'manifest.json')));
  const bytes = readFileSync(path.join(directory, 'strokes.json'));
  assert.equal(sha256(bytes), manifest.datasetSha256, 'Stroke dataset checksum mismatch');
  assert.equal(sha256(readFileSync(path.join(directory, 'reference.png'))), manifest.referencePngSha256, 'Reference image checksum mismatch');
  const data = JSON.parse(bytes);
  assert.equal(data.format, 'painterly-strokes'); assert.equal(data.version, 1);
  assert.equal(data.coordinateSpace, 'three-object-space');
  assert.deepEqual(data.assets, provenance().assets, 'Geometry/texture/shader identity mismatch');
  assert.deepEqual(data.assets, manifest.sources.assets, 'Manifest asset identity mismatch');
  return { manifest, data };
}
export async function replay(directory = defaultReference, output = newRun('replay'), benchmark = false) {
  safeOutput(output);
  const { data } = loadReference(directory);
  const before = Object.fromEntries(['strokes.json', 'reference.png', 'manifest.json'].map(file => [file, sha256(readFileSync(path.join(directory, file)))]));
  const session = await referenceBrowser(data);
  try {
    const exported = await session.page.evaluate(() => window.__reference.exportData());
    const { assets, ...expected } = data;
    assert.deepEqual(exported, expected, 'Imported/exported stroke data changed');
    const url = await session.page.evaluate(() => window.__reference.capture());
    const png = Buffer.from(url.split(',')[1], 'base64');
    const checks = assertCapture(png);
    mkdirSync(output, { recursive: true });
    writeFileSync(path.join(output, 'candidate.png'), png, { flag: 'wx' });
    const capture = { environment: await environment(session), state: session.state,
      datasetSha256: sha256(readFileSync(path.join(directory, 'strokes.json'))), roundTripDataEqual: true, checks };
    if (benchmark) capture.timing = await referenceTiming(session.page);
    if (session.errors.length) throw new Error(session.errors.join('\n'));
    saveJson(path.join(output, 'capture.json'), capture);
    const metrics = compareFiles(path.join(directory, 'reference.png'), path.join(output, 'candidate.png'), output, true);
    for (const [file, hash] of Object.entries(before)) assert.equal(sha256(readFileSync(path.join(directory, file))), hash, 'Reference was modified');
    return { output, ...metrics, samplerCalls: session.state.samplerCalls, timing: capture.timing, referenceUnchanged: true };
  } finally { await session.close(); }
}
async function referenceTiming(page) {
  const raw = await page.evaluate(() => new Promise(resolve => {
    let frame = 0, previous = null;
    const cpu = [], intervals = [];
    function tick(timestamp) {
      const start = performance.now();
      window.__reference.draw();
      const duration = performance.now() - start;
      if (frame++ >= 60) {
        cpu.push(duration);
        if (previous !== null) intervals.push(timestamp - previous);
        previous = timestamp;
      }
      if (cpu.length === 120) resolve({ cpu, intervals });
      else requestAnimationFrame(tick);
    }
    requestAnimationFrame(tick);
  }));
  return { warmup: 60, frames: 120, frameIntervals: statistics(raw.intervals), cpuSubmission: statistics(raw.cpu),
    gpuExecutionMs: null, gpuReason: 'Not instrumented; extension availability is recorded separately.', raw };
}
export async function interactiveSmoke(output = newRun('interactive')) {
  safeOutput(output);
  const session = await openBrowser();
  try {
    const timing = await originalTiming(session.page);
    assert.equal(await session.page.evaluate(() => typeof window.__reference), 'undefined');
    const before = await session.page.evaluate(() => document.querySelector('#glContainer canvas').toDataURL());
    const box = await session.page.locator('#glContainer canvas').boundingBox();
    await session.page.mouse.move(box.x + box.width / 2, box.y + box.height / 2);
    await session.page.mouse.down();
    await session.page.mouse.move(box.x + box.width / 2 + 120, box.y + box.height / 2 + 45, { steps: 12 });
    await session.page.mouse.up();
    await session.page.waitForFunction(before => document.querySelector('#glContainer canvas').toDataURL() !== before, before);
    await session.page.click('#pauseButton');
    const url = await session.page.evaluate(() => document.querySelector('#glContainer canvas').toDataURL());
    assert.notEqual(before, url, 'Camera drag had no visible effect');
    const png = Buffer.from(url.split(',')[1], 'base64');
    assertCapture(png);
    assert(await session.page.locator('#playButton').isVisible());
    await session.page.click('#playButton');
    assert(await session.page.locator('#pauseButton').isVisible());
    if (session.errors.length) throw new Error(session.errors.join('\n'));
    mkdirSync(output, { recursive: true });
    writeFileSync(path.join(output, 'interactive.png'), png, { flag: 'wx' });
    const report = { verdict: 'PASS', cameraDragChangedImage: true, pausePlayControls: true,
      referenceModeAbsent: true, environment: await environment(session), timing };
    saveJson(path.join(output, 'smoke.json'), report);
    return { output, verdict: 'PASS', cameraDragChangedImage: true, pausePlayControls: true };
  } finally { await session.close(); }
}
