// Deterministic 60 FPS MP4 + @anaarsonist/ruido Audio Renderer for Vox Launch Film
// Uses built-in Node 22 HTTP/WebSocket + installed Chromium Headless Shell + ffmpeg (zero extra npm deps)

import http from 'node:http';
import fs from 'node:fs';
import path from 'node:path';
import { spawn } from 'node:child_process';
import { fileURLToPath } from 'node:url';

const __dirname = path.dirname(fileURLToPath(import.meta.url));
const REPO_ROOT = path.resolve(__dirname, '../..');
const RUIDO_DIST = path.join(REPO_ROOT, 'scratch', 'ruido-pkg', 'package', 'dist');
const KEYFRAMES_DIR = path.join(REPO_ROOT, 'scratch', 'keyframes');

const CHROME_PATH = path.join(
  process.env.LOCALAPPDATA,
  'ms-playwright',
  'chromium_headless_shell-1243',
  'chrome-headless-shell-win64',
  'chrome-headless-shell.exe'
);
const FFMPEG_PATH = 'ffmpeg';

const MIME = {
  '.html': 'text/html; charset=utf-8',
  '.js': 'text/javascript; charset=utf-8',
  '.mjs': 'text/javascript; charset=utf-8',
  '.css': 'text/css; charset=utf-8',
  '.png': 'image/png',
  '.svg': 'image/svg+xml',
  '.wav': 'audio/wav',
};

const ONLY_KEYFRAMES = process.argv.includes('--keyframes-only');
const SKIP_AUDIO = process.argv.includes('--skip-audio');
const SKIP_KEYFRAMES = process.argv.includes('--skip-keyframes');
const USE_FAST_JPEG = !process.argv.includes('--png');

function startServer() {
  return new Promise((resolve) => {
    const server = http.createServer((req, res) => {
      const urlPath = (req.url || '/').split('?')[0];
      if (urlPath === '/audio-host') {
        res.writeHead(200, { 'Content-Type': 'text/html; charset=utf-8' });
        res.end(`<!doctype html><html><body><script type="module">
          import { renderVoxSoundtrack } from '/launch/score.mjs';
          window.__renderAudio = async () => {
            const res = await renderVoxSoundtrack({ duration: 20.0, sampleRate: 48000 });
            // Encode Uint8Array in chunks to avoid call stack limits
            const bytes = res.wavBytes;
            let bin = '';
            const chunk = 0x8000;
            for (let i = 0; i < bytes.length; i += chunk) {
              bin += String.fromCharCode(...bytes.subarray(i, i + chunk));
            }
            return {
              base64: btoa(bin),
              peak: res.peak,
              gain: res.gain,
              eventCount: res.eventCount,
              sampleRate: res.sampleRate,
              duration: res.duration,
            };
          };
          window.__audioReady = true;
        </script></body></html>`);
        return;
      }

      let filePath;
      if (urlPath.startsWith('/ruido/')) {
        filePath = path.join(RUIDO_DIST, urlPath.slice('/ruido/'.length));
      } else if (urlPath.startsWith('/launch/')) {
        filePath = path.join(__dirname, urlPath.slice('/launch/'.length));
      } else {
        filePath = path.join(__dirname, urlPath === '/' ? 'vox-launch.html' : urlPath.slice(1));
      }

      if (!fs.existsSync(filePath) || fs.statSync(filePath).isDirectory()) {
        res.writeHead(404);
        res.end('Not found');
        return;
      }
      const ext = path.extname(filePath);
      res.writeHead(200, { 'Content-Type': MIME[ext] || 'application/octet-stream' });
      fs.createReadStream(filePath).pipe(res);
    });
    server.listen(0, '127.0.0.1', () => {
      const addr = server.address();
      resolve({ server, port: addr.port });
    });
  });
}

async function waitForEndpoint(url, timeoutMs = 15000) {
  const start = Date.now();
  while (Date.now() - start < timeoutMs) {
    try {
      const res = await fetch(url);
      if (res.ok) return await res.json();
    } catch {}
    await new Promise((r) => setTimeout(r, 120));
  }
  throw new Error(`Timed out waiting for Chrome DevTools endpoint: ${url}`);
}

class CDP {
  constructor(wsUrl) {
    this.ws = new WebSocket(wsUrl);
    this.seq = 0;
    this.pending = new Map();
    this.openPromise = new Promise((resolve, reject) => {
      this.ws.addEventListener('open', resolve, { once: true });
      this.ws.addEventListener('error', reject, { once: true });
    });
    this.ws.addEventListener('message', (ev) => {
      const msg = JSON.parse(ev.data);
      if (msg.id && this.pending.has(msg.id)) {
        const { resolve, reject } = this.pending.get(msg.id);
        this.pending.delete(msg.id);
        if (msg.error) reject(new Error(JSON.stringify(msg.error)));
        else resolve(msg.result);
      }
    });
  }
  async send(method, params = {}) {
    await this.openPromise;
    const id = ++this.seq;
    return new Promise((resolve, reject) => {
      this.pending.set(id, { resolve, reject });
      this.ws.send(JSON.stringify({ id, method, params }));
    });
  }
  close() {
    this.ws.close();
  }
}

async function launchChrome(port) {
  const args = [
    `--remote-debugging-port=${port}`,
    '--headless=new',
    '--enable-webgl',
    '--ignore-gpu-blocklist',
    '--no-sandbox',
    '--disable-dev-shm-usage',
    '--disable-background-timer-throttling',
    '--autoplay-policy=no-user-gesture-required',
    '--window-size=1920,1080',
    'about:blank',
  ];
  const proc = spawn(CHROME_PATH, args, { stdio: ['ignore', 'ignore', 'pipe'] });
  const targets = await waitForEndpoint(`http://127.0.0.1:${port}/json/list`);
  const page = targets.find((t) => t.type === 'page') || targets[0];
  const cdp = new CDP(page.webSocketDebuggerUrl);
  return { proc, cdp };
}

async function evalJs(cdp, expression, awaitPromise = true) {
  const out = await cdp.send('Runtime.evaluate', {
    expression,
    returnByValue: true,
    awaitPromise,
  });
  if (out.exceptionDetails) {
    throw new Error(`JS error: ${JSON.stringify(out.exceptionDetails)}`);
  }
  return out.result?.value;
}

async function main() {
  if (!fs.existsSync(CHROME_PATH)) {
    throw new Error(`Chromium headless shell not found at ${CHROME_PATH}`);
  }
  fs.mkdirSync(KEYFRAMES_DIR, { recursive: true });

  const { server, port } = await startServer();
  const debugPort = 9300 + Math.floor(Math.random() * 500);
  const { proc, cdp } = await launchChrome(debugPort);

  try {
    await cdp.send('Page.enable');
    await cdp.send('Runtime.enable');
    await cdp.send('Emulation.setDeviceMetricsOverride', {
      width: 1920,
      height: 1080,
      deviceScaleFactor: 1,
      mobile: false,
    });

    // 1. Render @anaarsonist/ruido 20.0s soundtrack offline via Web Audio API
    const wavPath = path.join(__dirname, 'vox-music.wav');
    if (!SKIP_AUDIO || !fs.existsSync(wavPath)) {
      console.log('Synthesizing 20.0s soundtrack with @anaarsonist/ruido...');
      await cdp.send('Page.navigate', { url: `http://127.0.0.1:${port}/audio-host` });
      for (let i = 0; i < 80; i++) {
        const ready = await evalJs(cdp, 'Boolean(window.__audioReady)', false);
        if (ready) break;
        await new Promise((r) => setTimeout(r, 100));
      }
      const audioRes = await evalJs(cdp, 'window.__renderAudio()', true);
      fs.writeFileSync(wavPath, Buffer.from(audioRes.base64, 'base64'));
      console.log(
        `Saved vox-music.wav (${audioRes.eventCount} ruido events, peak=${audioRes.peak.toFixed(3)}, gain=${audioRes.gain.toFixed(3)})`
      );
    }

    // 2. Load Vox Launch HTML in deterministic export mode
    await cdp.send('Page.addScriptToEvaluateOnNewDocument', {
      source: 'window.__D3_EXPORTING__ = true;',
    });
    await cdp.send('Page.navigate', { url: `http://127.0.0.1:${port}/launch/vox-launch.html` });
    await new Promise((r) => setTimeout(r, 900));
    await evalJs(cdp, 'document.body.classList.add("exporting"); document.fonts ? document.fonts.ready : Promise.resolve()', true);
    await evalJs(cdp, 'window.dispatchEvent(new Event("resize"))', false);

    const meta = await evalJs(
      cdp,
      '({ duration: window.d3Motion.duration, fps: window.d3Motion.fps, width: window.d3Motion.width, height: window.d3Motion.height })',
      false
    );
    console.log('d3Motion:', meta);

    // 3. Save verification keyframes covering every scene & transition
    if (!SKIP_KEYFRAMES) {
      const sampleTimes = [0.0, 1.4, 3.35, 4.9, 6.8, 7.75, 8.85, 11.4, 13.0, 15.1, 18.8];
      for (const st of sampleTimes) {
        await evalJs(cdp, `window.d3Motion.renderAt(${st})`, false);
        const { data } = await cdp.send('Page.captureScreenshot', { format: 'png' });
        const kfFile = path.join(KEYFRAMES_DIR, `kf-${st.toFixed(2).replace('.', '_')}s.png`);
        fs.writeFileSync(kfFile, Buffer.from(data, 'base64'));
      }
      console.log(`Captured ${sampleTimes.length} keyframes to scratch/keyframes/`);
    }

    if (ONLY_KEYFRAMES) {
      return;
    }

    // 4. Render all 1200 frames at 60 FPS straight into ffmpeg + mux vox-music.wav
    const totalFrames = Math.round(meta.duration * meta.fps);
    const outMp4 = path.join(__dirname, 'vox-launch.mp4');

    const ff = spawn(
      FFMPEG_PATH,
      [
        '-y',
        '-f', 'image2pipe',
        '-vcodec', USE_FAST_JPEG ? 'mjpeg' : 'png',
        '-framerate', String(meta.fps),
        '-i', '-',
        '-i', wavPath,
        '-map', '0:v:0',
        '-map', '1:a:0',
        '-c:v', 'libx264',
        '-preset', 'fast',
        '-crf', '18',
        '-pix_fmt', 'yuv420p',
        '-c:a', 'aac',
        '-b:a', '192k',
        '-shortest',
        '-movflags', '+faststart',
        outMp4,
      ],
      { stdio: ['pipe', 'ignore', 'pipe'] }
    );

    let ffErr = '';
    ff.stderr.on('data', (d) => (ffErr += d.toString()));

    const t0 = Date.now();
    const shotOpts = USE_FAST_JPEG
      ? { format: 'jpeg', quality: 95, optimizeForSpeed: true }
      : { format: 'png', optimizeForSpeed: true };
    for (let f = 0; f < totalFrames; f++) {
      const t = f / meta.fps;
      await evalJs(cdp, `window.d3Motion.renderAt(${t.toFixed(6)})`, false);
      const { data } = await cdp.send('Page.captureScreenshot', shotOpts);
      const buf = Buffer.from(data, 'base64');
      if (!ff.stdin.write(buf)) {
        await new Promise((res) => ff.stdin.once('drain', res));
      }
      if ((f + 1) % 120 === 0 || f === totalFrames - 1) {
        const elapsed = (Date.now() - t0) / 1000;
        console.log(`Rendered frame ${f + 1}/${totalFrames} (${t.toFixed(2)}s) in ${elapsed.toFixed(1)}s`);
      }
    }

    ff.stdin.end();
    await new Promise((resolve, reject) => {
      ff.on('close', (code) => {
        if (code === 0) resolve();
        else reject(new Error(`ffmpeg exited ${code}:\n${ffErr.slice(-1500)}`));
      });
    });

    const stat = fs.statSync(outMp4);
    console.log(`Done! ${outMp4} (${(stat.size / (1024 * 1024)).toFixed(2)} MiB)`);
  } finally {
    cdp.close();
    proc.kill();
    server.close();
  }
}

main().catch((err) => {
  console.error(err);
  process.exit(1);
});
