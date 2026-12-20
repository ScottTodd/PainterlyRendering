import { PNG } from 'pngjs';
import { ssim } from 'ssim.js';
import { readFileSync, writeFileSync, mkdirSync, realpathSync } from 'node:fs';
import path from 'node:path';
import { pathToFileURL } from 'node:url';

export const metricOptions = { ssim: 'gaussian', windowSize: 11, bitDepth: 8,
  k1: 0.01, k2: 0.03, downsample: false, rgb2grayVersion: 'matlab', map: false };
export function decode(file) {
  const image = PNG.sync.read(readFileSync(file), { checkCRC: true });
  if (image.width < 11 || image.height < 11) throw new Error('Images must be at least 11x11 for the SSIM window.');
  return image;
}
export function whiteComposite(image) {
  const data = new Uint8ClampedArray(image.data.length);
  for (let i = 0; i < data.length; i += 4) {
    const alpha = image.data[i + 3];
    for (let c = 0; c < 3; c++) data[i + c] = Math.round((image.data[i + c] * alpha + 255 * (255 - alpha)) / 255);
    data[i + 3] = 255;
  }
  return { width: image.width, height: image.height, data };
}
export function compareImages(reference, candidate, exact = false) {
  if (reference.width !== candidate.width || reference.height !== candidate.height) throw new Error('Image resolution mismatch; resizing is forbidden.');
  const a = whiteComposite(reference), b = whiteComposite(candidate);
  const difference = new PNG({ width: a.width, height: a.height });
  let squaredError = 0, rawDifferentPixels = 0, maxRawDelta = 0, nonWhitePixels = 0;
  for (let i = 0; i < a.data.length; i += 4) {
    let rawChanged = false;
    for (let c = 0; c < 4; c++) {
      const delta = Math.abs(reference.data[i + c] - candidate.data[i + c]);
      maxRawDelta = Math.max(maxRawDelta, delta);
      rawChanged ||= delta !== 0;
    }
    rawDifferentPixels += Number(rawChanged);
    if (a.data[i] !== 255 || a.data[i + 1] !== 255 || a.data[i + 2] !== 255) nonWhitePixels++;
    for (let c = 0; c < 3; c++) {
      const delta = Math.abs(a.data[i + c] - b.data[i + c]);
      squaredError += delta * delta;
      difference.data[i + c] = delta;
    }
    difference.data[i + 3] = 255;
  }
  const mse = squaredError / (a.width * a.height * 3);
  const score = ssim(a, b, metricOptions).mssim;
  if (!Number.isFinite(score)) throw new Error('SSIM returned a non-finite value.');
  const pass = score >= 0.95 && (!exact || rawDifferentPixels === 0);
  return { difference, metrics: { verdict: pass ? 'PASS' : 'FAIL', width: a.width, height: a.height,
    ssim: score, ssimThreshold: 0.95, exactRgbaRequired: exact, rawDifferentPixels, maxRawChannelDelta: maxRawDelta,
    mse, psnrDb: mse === 0 ? null : 10 * Math.log10(255 * 255 / mse), psnrInfinite: mse === 0,
    referenceNonWhitePixels: nonWhitePixels, colourPolicy: 'RGBA retained; metrics/diff use RGB composited over white with rounded 8-bit encoded channels.',
    ssimOptions: metricOptions } };
}
export function compareFiles(reference, candidate, output, exact = false) {
  const a = decode(reference), b = decode(candidate);
  const result = compareImages(a, b, exact);
  mkdirSync(output, { recursive: true });
  if (realpathSync(output) === path.dirname(realpathSync(reference))) throw new Error('Comparison outputs cannot be written into the reference directory.');
  writeFileSync(path.join(output, 'difference.png'), PNG.sync.write(result.difference), { flag: 'wx' });
  writeFileSync(path.join(output, 'metrics.json'), JSON.stringify(result.metrics, null, 2) + '\n', { flag: 'wx' });
  return result.metrics;
}
if (process.argv[1] && import.meta.url === pathToFileURL(path.resolve(process.argv[1])).href) {
  try {
    const [reference, candidate, output, option] = process.argv.slice(2);
    if (!reference || !candidate || !output || (option && option !== '--exact')) throw new Error('Usage: compare.mjs REF.png CANDIDATE.png OUTPUT_DIRECTORY [--exact]');
    const metrics = compareFiles(reference, candidate, output, option === '--exact');
    console.log(JSON.stringify(metrics, null, 2));
    process.exitCode = metrics.verdict === 'PASS' ? 0 : 1;
  } catch (error) { console.error(JSON.stringify({ verdict: 'ERROR', error: error.message })); process.exitCode = 2; }
}
