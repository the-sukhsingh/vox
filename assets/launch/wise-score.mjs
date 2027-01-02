// Vox "Wise-style" Kinetic Launch Film — 128 BPM Minimal Electronic Groove + Precision SFX
// Powered by @anaarsonist/ruido · 18.00s (38.4 beats @ 128 BPM, 1 beat = 0.46875s)

import { defineCue, defineTheme, renderToBuffer } from '/ruido/index.js';
import { tone, fm, noise, struck, impact, knock, air, thud } from '/ruido/layers.js';
import { hall, room, echo, saturate } from '/ruido/effects.js';
import { plastic, synth } from '/ruido/themes.js';

const tightRoom = room({ decay: 0.28, predelay: 0.004, damping: 0.7, tone: 3800, mix: 0.12 });
const wideHall = hall({ decay: 1.8, predelay: 0.015, damping: 0.55, tone: 4200, mix: 0.24 });
const slapEcho = echo({ time: 0.1875, feedback: 0.30, tone: 2800, spread: true, mix: 0.16 });
const grit = saturate({ drive: 2.2, tone: 3600, mix: 0.45 });

const B = 60 / 128; // 0.46875s per beat

const N = {
  E2: 82.41, F2: 87.31, G2: 98.00, A2: 110.00, B2: 123.47,
  C3: 130.81, D3: 146.83, E3: 164.81, F3: 174.61, G3: 196.00, A3: 220.00, B3: 246.94,
  C4: 261.63, D4: 293.66, E4: 329.63, F4: 349.23, G4: 392.00, A4: 440.00, B4: 493.88,
  C5: 523.25, D5: 587.33, E5: 659.25, F5: 698.46, G5: 783.99, A5: 880.00, B5: 987.77,
  C6: 1046.50,
};

// Sleek four-on-the-floor electronic punch kick (Wise ad energy)
const punchKick = (peak = 0.34) => defineCue({
  gain: 1.0,
  room: 0.0,
  layers: [
    tone({ frequency: 142, glideTo: 46, glideTime: 0.052, waveform: 'sine', attack: 0.001, decay: 0.165, peak }),
    knock(185, { decay: 0.022, peak: peak * 0.36 }),
    noise({ color: 'white', type: 'bandpass', frequency: 2400, q: 1.0, attack: 0.001, decay: 0.006, peak: peak * 0.16 }),
  ],
});

// Crisp off-beat house hat
const crispHat = (peak = 0.085, decay = 0.036, pan = 0.14) => defineCue({
  gain: 1.0,
  room: 0.3,
  effects: [tightRoom],
  layers: [
    noise({ color: 'white', type: 'highpass', frequency: 7400, q: 0.7, attack: 0.001, decay, peak, pan }),
  ],
});

// Snappy dry clap/rimshot on beats 2 & 4
const snapClap = (peak = 0.16) => defineCue({
  gain: 1.0,
  room: 0.5,
  effects: [tightRoom],
  layers: [
    knock(460, { decay: 0.02, peak: peak * 0.55 }),
    noise({ color: 'white', type: 'bandpass', frequency: 2200, q: 1.0, attack: 0.001, decay: 0.042, peak: peak * 0.72 }),
    noise({ color: 'pink', type: 'bandpass', frequency: 3800, q: 1.2, attack: 0.001, decay: 0.028, peak: peak * 0.42, offset: 0.009 }),
  ],
});

// Deep bouncy house bass stab
const bassStab = (freq, peak = 0.28, dur = 0.24) => defineCue({
  gain: 1.0,
  room: 0.0,
  layers: [
    fm({
      frequency: freq,
      ratio: 1,
      waveform: 'sawtooth',
      modulatorWaveform: 'sine',
      index: 1.4,
      indexTo: 0.15,
      indexTime: dur * 0.7,
      attack: 0.004,
      decay: dur,
      peak,
      filter: { type: 'lowpass', frequency: 680, q: 1.2, glideTo: 180, glideTime: dur * 0.7 },
    }),
    tone({ frequency: freq, waveform: 'sine', attack: 0.004, decay: dur * 1.15, peak: peak * 0.8 }),
  ],
});

// Warm filtered chord pluck (tight rhythmic energy)
const chordPluck = (freqs, peak = 0.068, dur = 0.24, cutoff = 1850) => defineCue({
  gain: 1.0,
  room: 0.35,
  effects: [tightRoom, slapEcho],
  layers: freqs.map((freq, idx) =>
    fm({
      frequency: freq,
      ratio: 2,
      waveform: 'triangle',
      modulatorWaveform: 'sine',
      index: 1.25,
      indexTo: 0.15,
      indexTime: dur * 0.75,
      attack: 0.003,
      decay: dur,
      peak: peak * (idx === 0 ? 1.1 : 0.9),
      pan: ((idx / Math.max(1, freqs.length - 1)) - 0.5) * 0.5,
      filter: { type: 'lowpass', frequency: cutoff, q: 0.9, glideTo: cutoff * 0.45, glideTime: dur },
    })
  ),
});

// Crisp tactile word-pop tick (used on inline pills & word hits)
const popTick = (pitch = 0, peak = 0.18) => defineCue({
  gain: 1.0,
  room: 0.0,
  layers: [
    impact({
      peak,
      pitch,
      seed: 31 + Math.abs(Math.round(pitch * 5)),
      contact: 0.0002,
      coherence: 0.5,
      hits: [
        { at: 0, bands: [[280, -18, 0.032], [950, -6, 0.015], [2600, 0, 0.007], [6800, -16, 0.004]] },
        { at: 0.006, bands: [[780, -14, 0.018], [2100, -8, 0.009]] },
      ],
    }),
  ],
});

// Rapid glitch scramble burst for scene 3 ("never left")
const glitchBurst = defineCue({
  gain: 1.0,
  room: 0.0,
  effects: [grit],
  layers: [
    noise({ color: 'white', type: 'bandpass', frequency: 3200, q: 2.2, attack: 0.001, decay: 0.025, peak: 0.18 }),
    tone({ frequency: 980, waveform: 'square', attack: 0.001, decay: 0.018, peak: 0.075, offset: 0.025 }),
    noise({ color: 'white', type: 'bandpass', frequency: 4800, q: 2.8, attack: 0.001, decay: 0.020, peak: 0.16, offset: 0.06 }),
    tone({ frequency: 420, waveform: 'sawtooth', attack: 0.001, decay: 0.022, peak: 0.09, offset: 0.095 }),
    noise({ color: 'white', type: 'highpass', frequency: 5200, attack: 0.001, decay: 0.024, peak: 0.14, offset: 0.13 }),
  ],
});

// Explosive drop impact for full-bleed Vox Coral reveal (4.75s) & finale (16.55s)
const brandDrop = (chordFreqs, peak = 0.36) => defineCue({
  gain: 1.0,
  room: 0.0,
  effects: [wideHall],
  layers: [
    tone({ frequency: 135, glideTo: 42, glideTime: 0.11, waveform: 'sine', attack: 0.002, decay: 0.42, peak }),
    thud(140, { decay: 0.14, peak: peak * 0.42 }),
    ...chordFreqs.map((f, i) =>
      fm({
        frequency: f,
        ratio: 2,
        index: 1.8,
        indexTo: 0.25,
        indexTime: 0.65,
        attack: 0.008,
        decay: 0.95,
        peak: 0.078,
        pan: ((i / Math.max(1, chordFreqs.length - 1)) - 0.5) * 0.6,
      })
    ),
    noise({ color: 'pink', type: 'bandpass', frequency: 2400, q: 0.7, attack: 0.004, decay: 0.22, peak: 0.09 }),
  ],
});

// Whoosh / sweep
const sweepCue = (from, to, dur = 0.26, peak = 0.11) => defineCue({
  gain: 1.0,
  room: 0.4,
  effects: [tightRoom],
  layers: [air(from, to, { attack: 0.04, decay: dur, peak })],
});

// Crisp notification ping for rapid language cuts & chat bubbles
const pingNote = (freq, peak = 0.14) => defineCue({
  gain: 1.0,
  room: 0.4,
  effects: [tightRoom, slapEcho],
  layers: [
    ...struck({ frequency: freq, material: 'glass', attack: 0.002, decay: 0.24, peak, hardness: 2200, contact: peak * 0.28, shimmer: 4 }),
  ],
});

// Custom theme
const voxWiseTheme = defineTheme({
  name: 'vox-wise',
  extends: synth,
  space: tightRoom,
  cues: {
    tap: plastic.cues.tap,
  },
});

export function getWiseScoreEvents() {
  const events = [];
  const add = (t, cue, opts = {}) => events.push({ t, cue, opts });

  // ── 0.00 - 1.55s: Inline Pill Hooks ──────────────────────────────────────────
  add(0.04, popTick(-1, 0.20));
  add(0.22, pingNote(N.E5, 0.09));     // [3.8× faster] pill pop
  add(0.47, punchKick(0.22));
  add(0.85, popTick(-4, 0.22));        // Snap to "Cloud gets [↓ slower]"
  add(0.92, bassStab(N.A2, 0.20, 0.30));
  add(1.32, crispHat(0.075));

  // ── 1.55 - 2.85s: Scrolling Friction Wheel + Split Clock ─────────────────────
  for (let i = 0; i < 8; i++) {
    add(1.62 + i * 0.14, popTick(i % 2 === 0 ? 3 : 5, 0.11));
  }
  add(1.55, punchKick(0.26));
  add(2.02, punchKick(0.27));
  add(2.15, sweepCue(500, 2200, 0.22, 0.09)); // Split screen wipe
  add(2.49, punchKick(0.28));
  add(2.60, snapClap(0.11));

  // ── 2.85 - 4.75s: Dark Manifesto + Italic Serif + Glitch Scramble ────────────
  add(2.85, bassStab(N.F2, 0.26, 0.45));
  add(2.85, chordPluck([N.F3, N.A3, N.C4, N.E4], 0.06, 0.48, 1200));
  add(3.22, popTick(-2, 0.16)); // "What if your voice"
  add(3.56, popTick(2, 0.17));  // "never left"
  // Rapid scramble glitch (3.90 - 4.35s)
  add(3.92, glitchBurst);
  add(4.12, glitchBurst);
  add(4.35, sweepCue(600, 3800, 0.38, 0.14)); // Pre-drop riser into Coral!
  add(4.52, crispHat(0.09, 0.06));

  // ── 4.75 - 6.20s: EXPLOSIVE FULL-BLEED VOX CORAL DROP ("meet Vox") ───────────
  add(4.75, brandDrop([N.F3, N.A3, N.C4, N.E4, N.G4], 0.38));
  add(5.22, punchKick(0.32));
  add(5.22, chordPluck([N.A3, N.C4, N.E4, N.G4], 0.072, 0.22, 2200));
  add(5.45, crispHat(0.088));
  add(5.69, punchKick(0.32));
  add(5.69, snapClap(0.16));
  add(5.92, crispHat(0.085));

  // ── 6.20 - 9.40s: Inline Morph Input -> Expanded Composer Card ──────────────
  // Tight 128 BPM house groove!
  const grooveStart = 6.20;
  for (let i = 0; i < 7; i++) {
    const bt = grooveStart + i * B;
    add(bt, punchKick(0.31));
    if (i % 2 === 1) add(bt, snapClap(0.14));
    add(bt + B * 0.5, crispHat(0.082, 0.032, i % 2 === 0 ? 0.15 : -0.15));
  }
  add(6.20, bassStab(N.A2, 0.25, 0.26));
  add(6.20, chordPluck([N.A3, N.C4, N.E4, N.G4], 0.068, 0.22, 1950));
  add(6.95, bassStab(N.A2, 0.24, 0.22));
  add(7.15, popTick(1, 0.24));   // Cursor clicks inline pill -> expands!
  add(7.18, sweepCue(900, 2600, 0.18, 0.08));
  // Subtle typing micro-clicks during live phrase entry
  for (let k = 0; k < 10; k++) {
    add(7.46 + k * 0.085, popTick((k % 3) * 2 - 2, 0.085));
  }
  add(8.08, bassStab(N.F2, 0.26, 0.26));
  add(8.08, chordPluck([N.F3, N.A3, N.C4, N.E4], 0.070, 0.24, 2100));
  add(8.42, pingNote(N.C5, 0.08)); // live chip pop
  add(8.56, pingNote(N.E5, 0.08)); // live chip pop
  add(8.98, popTick(4, 0.26));     // Cursor clicks circular coral ↑ send!
  add(9.02, pingNote(N.G5, 0.14));

  // ── 9.40 - 11.45s: Instant Paste Chat Bubbles ──────────────────────────────
  for (let i = 0; i < 4; i++) {
    const bt = 9.48 + i * B;
    add(bt, punchKick(0.30));
    if (i % 2 === 1) add(bt, snapClap(0.145));
    add(bt + B * 0.5, crispHat(0.085, 0.032, i % 2 === 0 ? -0.15 : 0.15));
  }
  add(9.48, bassStab(N.G2, 0.25, 0.28));
  add(9.52, pingNote(N.C5, 0.12)); // Bubble 1 ("You")
  add(10.05, pingNote(N.D5, 0.12)); // Bubble 2 ("Already pasted?")
  add(10.55, bassStab(N.C3, 0.26, 0.26));
  add(10.58, pingNote(N.G5, 0.13)); // Bubble 3 ("3.8× faster. Zero cloud.")

  // ── 11.45 - 13.55s: 3 Rapid Bold Full-Bleed Language Cuts ──────────────────
  add(11.45, punchKick(0.34));
  add(11.45, chordPluck([N.F3, N.A3, N.C4, N.F4], 0.082, 0.28, 2400));
  add(11.47, pingNote(N.A5, 0.11)); // EN

  add(12.15, punchKick(0.34));
  add(12.15, snapClap(0.16));
  add(12.15, chordPluck([N.G3, N.B3, N.D4, N.G4], 0.082, 0.28, 2500));
  add(12.17, pingNote(N.B5, 0.11)); // HI/UR

  add(12.85, punchKick(0.35));
  add(12.85, chordPluck([N.A3, N.C4, N.E4, N.A4], 0.086, 0.28, 2600));
  add(12.87, pingNote(N.C6, 0.115)); // JA

  // ── 13.55 - 14.35s: Black Strobe "any" -> "language" ───────────────────────
  add(13.55, punchKick(0.36));
  add(13.55, bassStab(N.E2, 0.28, 0.22));
  add(13.94, snapClap(0.20));
  add(13.96, sweepCue(700, 3600, 0.36, 0.13));

  // ── 14.35 - 16.55s: Coral Mask Grow -> Tilted Studio Reveal ────────────────
  add(14.35, brandDrop([N.F3, N.A3, N.C4, N.E4], 0.33));
  add(14.82, punchKick(0.31));
  add(14.82, bassStab(N.F2, 0.25, 0.24));
  add(15.05, crispHat(0.085));
  add(15.29, punchKick(0.32));
  add(15.29, snapClap(0.15));
  add(15.29, chordPluck([N.C4, N.E4, N.G4, N.B4], 0.075, 0.26, 2300));
  add(15.76, punchKick(0.32));
  add(16.00, crispHat(0.09));
  add(16.23, snapClap(0.16));

  // ── 16.55 - 18.00s: Full-Bleed Coral Vox Lockup End Card ───────────────────
  add(16.55, brandDrop([N.F3, N.C4, N.E4, N.G4, N.A4], 0.36));
  add(17.10, pingNote(N.C6, 0.075));

  return events;
}

export async function renderWiseSoundtrack({ duration = 18.0, sampleRate = 48000 } = {}) {
  const totalFrames = Math.ceil(duration * sampleRate);
  const mixL = new Float32Array(totalFrames);
  const mixR = new Float32Array(totalFrames);

  const events = getWiseScoreEvents();
  for (let i = 0; i < events.length; i++) {
    const ev = events[i];
    const buf = await renderToBuffer(ev.cue, {
      theme: voxWiseTheme,
      sampleRate,
      seed: 2200 + i * 29,
      tail: true,
      ...ev.opts,
    });
    const startIdx = Math.max(0, Math.floor(ev.t * sampleRate));
    const len = Math.min(buf.length, totalFrames - startIdx);
    const chL = buf.getChannelData(0);
    const chR = buf.numberOfChannels > 1 ? buf.getChannelData(1) : chL;
    for (let s = 0; s < len; s++) {
      mixL[startIdx + s] += chL[s];
      mixR[startIdx + s] += chR[s];
    }
  }

  // Tight intro & smooth tail fadeout
  const fadeIn = Math.floor(0.015 * sampleRate);
  const fadeOut0 = Math.floor(17.15 * sampleRate);
  const fadeOut1 = Math.floor(17.94 * sampleRate);
  for (let s = 0; s < totalFrames; s++) {
    let env = 1.0;
    if (s < fadeIn) env *= s / fadeIn;
    if (s > fadeOut0) {
      const p = Math.min(1, (s - fadeOut0) / (fadeOut1 - fadeOut0));
      env *= Math.cos(p * Math.PI * 0.5) ** 1.3;
    }
    if (s >= fadeOut1) env = 0;
    mixL[s] *= env;
    mixR[s] *= env;
  }

  let peak = 0;
  for (let s = 0; s < totalFrames; s++) {
    peak = Math.max(peak, Math.abs(mixL[s]), Math.abs(mixR[s]));
  }
  const gain = peak > 0.001 ? 0.89 / peak : 1.0;

  const numChannels = 2;
  const bytesPerSample = 2;
  const dataSize = totalFrames * numChannels * bytesPerSample;
  const buffer = new ArrayBuffer(44 + dataSize);
  const view = new DataView(buffer);
  const w = (o, s) => { for (let i = 0; i < s.length; i++) view.setUint8(o + i, s.charCodeAt(i)); };
  w(0, 'RIFF');
  view.setUint32(4, 36 + dataSize, true);
  w(8, 'WAVE');
  w(12, 'fmt ');
  view.setUint32(16, 16, true);
  view.setUint16(20, 1, true);
  view.setUint16(22, numChannels, true);
  view.setUint32(24, sampleRate, true);
  view.setUint32(28, sampleRate * numChannels * bytesPerSample, true);
  view.setUint16(32, numChannels * bytesPerSample, true);
  view.setUint16(34, 16, true);
  w(36, 'data');
  view.setUint32(40, dataSize, true);

  let off = 44;
  for (let s = 0; s < totalFrames; s++) {
    const l = Math.tanh(mixL[s] * gain * 1.12) / Math.tanh(1.12);
    const r = Math.tanh(mixR[s] * gain * 1.12) / Math.tanh(1.12);
    view.setInt16(off, Math.max(-32767, Math.min(32767, Math.round(l * 32767))), true);
    view.setInt16(off + 2, Math.max(-32767, Math.min(32767, Math.round(r * 32767))), true);
    off += 4;
  }

  return { wavBytes: new Uint8Array(buffer), peak, gain, eventCount: events.length, duration, sampleRate };
}
