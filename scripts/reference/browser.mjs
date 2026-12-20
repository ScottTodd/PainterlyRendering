import { chromium } from 'playwright-core';
import express from 'express';
import { existsSync, readFileSync } from 'node:fs';
import path from 'node:path';
import { createHash } from 'node:crypto';
import { execFileSync } from 'node:child_process';

export const sha256 = value => createHash('sha256').update(value).digest('hex');
export const assetFiles = ['assets/model/sphere.js', 'assets/texture/stroke1.png',
  'assets/shader/depth.vs.glsl', 'assets/shader/depth.fs.glsl',
  'assets/shader/stroke.vs.glsl', 'assets/shader/stroke.fs.glsl'];
export function provenance() {
  return { revision: execFileSync('git', ['rev-parse', 'HEAD'], { encoding: 'utf8' }).trim(),
    assets: Object.fromEntries(assetFiles.map(file => [file, sha256(readFileSync(file))])),
    rendererSources: Object.fromEntries(['Graphics', 'Game', 'StrokeMesh', 'StrokeMeshLayer',
      'meshVerticesNormalsUVs'].map(name => {
      const file = `assets/script/${name}.coffee`;
      return [file, sha256(readFileSync(file))];
    })) };
}
export function statistics(values) {
  const sorted = [...values].sort((a, b) => a - b);
  const percentile = p => sorted[Math.min(sorted.length - 1, Math.floor(p * sorted.length))];
  return { count: values.length, meanMs: values.reduce((a, b) => a + b, 0) / values.length,
    medianMs: percentile(0.5), p95Ms: percentile(0.95), minMs: sorted[0], maxMs: sorted.at(-1) };
}
export async function openBrowser(query = '') {
  const app = express();
  app.use(express.static(path.resolve('public')));
  const server = await new Promise((resolve, reject) => {
    const listener = app.listen(0, '127.0.0.1', () => resolve(listener));
    listener.once('error', reject);
  });
  const executablePath = process.env.BROWSER_PATH ?? [
    'C:/Program Files/Google/Chrome/Application/chrome.exe',
    'C:/Program Files (x86)/Microsoft/Edge/Application/msedge.exe',
  ].find(existsSync);
  if (!executablePath) { server.close(); throw new Error('Set BROWSER_PATH to an installed Chrome/Edge executable; no browser is downloaded.'); }
  let browser;
  try {
    browser = await chromium.launch({ executablePath, headless: true, chromiumSandbox: true });
    const context = await browser.newContext({ viewport: { width: 1280, height: 900 }, deviceScaleFactor: 1 });
    const page = await context.newPage();
    const errors = [];
    const blocked = new Set();
    const origin = `http://127.0.0.1:${server.address().port}`;
    await page.route('**/*', route => {
      const url = new URL(route.request().url());
      if (url.origin === origin) return route.continue();
      blocked.add(url.origin);
      return route.abort();
    });
    page.on('pageerror', error => errors.push(error.message));
    page.on('console', message => {
      if (message.type() === 'error' && !message.text().includes('ERR_FAILED') &&
        !message.text().includes('404')) errors.push(message.text());
    });
    page.on('response', response => {
      if (response.url().startsWith(origin) && response.status() >= 400 &&
        !response.url().endsWith('favicon.ico')) errors.push(`HTTP ${response.status()}: ${response.url()}`);
    });
    await page.addInitScript(() => {
      const raf = window.requestAnimationFrame.bind(window);
      window.__baselineTiming = null;
      window.requestAnimationFrame = callback => raf(timestamp => {
        const state = window.__baselineTiming;
        const start = performance.now();
        callback(timestamp);
        // Playwright's own waitForFunction also schedules RAF callbacks. Count
        // only the original Game.gameLoop callback, not automation polling.
        if (state && !state.done && callback.toString().includes('gameLoop')) {
          state.callbackSource = callback.toString();
          state.seen++;
          if (state.seen > state.warmup) {
            state.cpu.push(performance.now() - start);
            if (state.previous !== null) state.intervals.push(timestamp - state.previous);
            state.previous = timestamp;
            if (state.cpu.length >= state.frames) state.done = true;
          }
        }
      });
    });
    await page.goto(origin + '/' + query);
    return { page, browser, errors, blocked, executablePath,
      async close() { await browser.close(); await new Promise(resolve => server.close(resolve)); } };
  } catch (error) { await browser?.close(); server.close(); throw error; }
}
export async function environment(session) {
  return { browserVersion: session.browser.version(), executablePath: session.executablePath,
    viewport: { width: 1280, height: 900 }, headless: true, chromiumSandbox: true,
    blockedExternalOrigins: [...session.blocked],
    ...await session.page.evaluate(() => {
      const canvas = document.querySelector('#glContainer canvas');
      const gl = canvas.getContext('webgl') || canvas.getContext('experimental-webgl');
      const debug = gl.getExtension('WEBGL_debug_renderer_info');
      return { userAgent: navigator.userAgent, devicePixelRatio, width: canvas.width, height: canvas.height,
        webgl: gl.getParameter(gl.VERSION), vendor: gl.getParameter(gl.VENDOR),
        renderer: debug ? gl.getParameter(debug.UNMASKED_RENDERER_WEBGL) : gl.getParameter(gl.RENDERER),
        timerQueryAvailable: !!gl.getExtension('EXT_disjoint_timer_query'),
        contextAttributes: gl.getContextAttributes() };
    }) };
}
export async function originalTiming(page, warmup = 60, frames = 120) {
  await page.waitForFunction(() => Number(document.querySelector('#frameRateNumber')?.textContent) > 0);
  await page.evaluate(({ warmup, frames }) => {
    window.__baselineTiming = { warmup, frames, seen: 0, cpu: [], intervals: [], previous: null, done: false };
  }, { warmup, frames });
  await page.waitForFunction(() => window.__baselineTiming.done, null, { timeout: 60000 });
  const values = await page.evaluate(() => ({ ...window.__baselineTiming,
    displayedFps: document.querySelector('#frameRateNumber').textContent }));
  return { warmup, frames, frameIntervals: statistics(values.intervals),
    wholeLoopCpu: statistics(values.cpu), displayedFps: values.displayedFps,
    gpuExecutionMs: null, gpuReason: 'Not instrumented; CPU callback duration is not GPU time.',
    callbackSource: values.callbackSource,
    raw: { intervals: values.intervals, cpu: values.cpu } };
}
