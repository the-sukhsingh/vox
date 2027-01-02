// Render the 18.00s 128 BPM Wise-style @anaarsonist/ruido soundtrack to assets/launch/vox-wise-music.wav
import http from 'node:http';
import fs from 'node:fs';
import path from 'node:path';
import { spawn } from 'node:child_process';
import { fileURLToPath } from 'node:url';

const __dirname = path.dirname(fileURLToPath(import.meta.url));
const REPO_ROOT = path.resolve(__dirname, '../..');
const RUIDO_DIST = path.join(REPO_ROOT, 'scratch', 'ruido-pkg', 'package', 'dist');
const CHROME_PATH = path.join(
  process.env.LOCALAPPDATA,
  'ms-playwright',
  'chromium_headless_shell-1243',
  'chrome-headless-shell-win64',
  'chrome-headless-shell.exe'
);

const MIME = { '.js': 'text/javascript; charset=utf-8', '.mjs': 'text/javascript; charset=utf-8' };

const server = http.createServer((req, res) => {
  const urlPath = (req.url || '/').split('?')[0];
  if (urlPath === '/host') {
    res.writeHead(200, { 'Content-Type': 'text/html; charset=utf-8' });
    res.end(`<!doctype html><html><body><script type="module">
      import { renderWiseSoundtrack } from '/launch/wise-score.mjs';
      window.__go = async () => {
        const r = await renderWiseSoundtrack({ duration: 18.0, sampleRate: 48000 });
        const bytes = r.wavBytes;
        let bin = '';
        for (let i = 0; i < bytes.length; i += 0x8000) bin += String.fromCharCode(...bytes.subarray(i, i + 0x8000));
        return { base64: btoa(bin), peak: r.peak, gain: r.gain, eventCount: r.eventCount };
      };
      window.__ready = true;
    </script></body></html>`);
    return;
  }
  const fp = urlPath.startsWith('/ruido/')
    ? path.join(RUIDO_DIST, urlPath.slice('/ruido/'.length))
    : path.join(__dirname, urlPath.slice('/launch/'.length));
  if (!fs.existsSync(fp)) { res.writeHead(404); res.end(); return; }
  res.writeHead(200, { 'Content-Type': MIME[path.extname(fp)] || 'application/octet-stream' });
  fs.createReadStream(fp).pipe(res);
});

await new Promise((r) => server.listen(0, '127.0.0.1', r));
const port = server.address().port;
const dbg = 9400 + Math.floor(Math.random() * 400);
const proc = spawn(CHROME_PATH, [`--remote-debugging-port=${dbg}`, '--headless=new', '--no-sandbox', '--autoplay-policy=no-user-gesture-required', 'about:blank'], { stdio: 'ignore' });

try {
  let targets;
  for (let i = 0; i < 60; i++) {
    try { const res = await fetch(`http://127.0.0.1:${dbg}/json/list`); if (res.ok) { targets = await res.json(); break; } } catch {}
    await new Promise((r) => setTimeout(r, 120));
  }
  const ws = new WebSocket((targets.find((t) => t.type === 'page') || targets[0]).webSocketDebuggerUrl);
  let id = 0;
  const pend = new Map();
  ws.addEventListener('message', (e) => { const m = JSON.parse(e.data); if (m.id && pend.has(m.id)) { const p = pend.get(m.id); pend.delete(m.id); m.error ? p.rej(m.error) : p.res(m.result); } });
  await new Promise((r) => ws.addEventListener('open', r, { once: true }));
  const send = (method, params = {}) => new Promise((res, rej) => { const i = ++id; pend.set(i, { res, rej }); ws.send(JSON.stringify({ id: i, method, params })); });

  await send('Page.enable');
  await send('Runtime.enable');
  await send('Page.navigate', { url: `http://127.0.0.1:${port}/host` });
  for (let i = 0; i < 60; i++) {
    const ok = await send('Runtime.evaluate', { expression: 'Boolean(window.__ready)', returnByValue: true });
    if (ok.result?.value) break;
    await new Promise((r) => setTimeout(r, 100));
  }
  const out = await send('Runtime.evaluate', { expression: 'window.__go()', returnByValue: true, awaitPromise: true });
  if (out.exceptionDetails) throw new Error(JSON.stringify(out.exceptionDetails));
  const v = out.result.value;
  const dest = path.join(__dirname, 'vox-wise-music.wav');
  fs.writeFileSync(dest, Buffer.from(v.base64, 'base64'));
  console.log(`Saved ${dest} (${v.eventCount} ruido events, peak=${v.peak.toFixed(3)}, gain=${v.gain.toFixed(3)})`);
  ws.close();
} finally {
  proc.kill();
  server.close();
}
