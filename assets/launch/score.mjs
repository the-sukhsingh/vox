// Vox 20-second Launch Film — Musical Score & Sonic Design powered by @anaarsonist/ruido
// Key: F Major / Lydian warmth · Tempo: 120 BPM (1 beat = 0.50s, 1 bar = 2.00s, 10 bars = 20.00s)

import { defineCue, defineTheme, renderToBuffer } from '/ruido/index.js';
import { tone, fm, noise, struck, impact, knock, air, thud } from '/ruido/layers.js';
import { hall, room, echo } from '/ruido/effects.js';
import { wood, plastic, synth } from '/ruido/themes.js';

// Shared spaces created once at module level per ruido best practices
const studioHall = hall({ decay: 2.4, predelay: 0.02, damping: 0.58, tone: 3400, mix: 0.28 });
const warmRoom = room({ decay: 0.42, predelay: 0.006, damping: 0.65, tone: 2800, mix: 0.14 });
const softEcho = echo({ time: 0.25, feedback: 0.28, tone: 2400, spread: true, mix: 0.18 });

// Note helpers (Hz)
const N = {
  F2: 87.31, G2: 98.00, A2: 110.00, Bb2: 116.54, C3: 130.81, D3: 146.83, E3: 164.81,
  F3: 174.61, G3: 196.00, A3: 220.00, Bb3: 233.08, C4: 261.63, D4: 293.66, E4: 329.63,
  F4: 349.23, G4: 392.00, A4: 440.00, Bb4: 466.16, C5: 523.25, D5: 587.33, E5: 659.25,
  F5: 698.46, G5: 783.99, A5: 880.00, C6: 1046.50,
};

// Reusable custom ruido instruments
const marimbaNote = (freq, peak = 0.14, decay = 0.36, pan = 0, hardness = 1200) => defineCue({
  gain: 1.0,
  room: 0.9,
  effects: [warmRoom, softEcho],
  layers: [
    ...struck({
      frequency: freq,
      material: 'marimba',
      attack: 0.003,
      decay,
      peak,
      hardness,
      contact: peak * 0.22,
      damping: 0.82,
      pan,
    }),
  ],
});

const feltPadChord = (freqs, hold = 1.65, peak = 0.055, cutoff = 1150) => defineCue({
  gain: 1.0,
  room: 0.0,
  effects: [studioHall],
  layers: freqs.map((freq, idx) =>
    fm({
      frequency: freq,
      ratio: 1,
      waveform: 'triangle',
      modulatorWaveform: 'sine',
      index: 0.45,
      indexTo: 0.12,
      indexTime: hold * 0.9,
      attack: 0.22,
      decay: 0.45,
      sustain: 0.68,
      hold,
      release: 0.95,
      peak: peak * (idx === 0 ? 1.15 : 0.92),
      pan: ((idx / Math.max(1, freqs.length - 1)) - 0.5) * 0.55,
      filter: { type: 'lowpass', frequency: cutoff, q: 0.7, glideTo: cutoff * 0.78, glideTime: hold },
    })
  ),
});

const warmBassNote = (freq, dur = 0.42, peak = 0.24) => defineCue({
  gain: 1.0,
  room: 0.0,
  layers: [
    tone({
      frequency: freq,
      waveform: 'sine',
      attack: 0.012,
      decay: dur,
      peak,
      filter: { type: 'lowpass', frequency: 340, q: 0.8 },
    }),
    tone({
      frequency: freq * 2,
      waveform: 'triangle',
      attack: 0.015,
      decay: dur * 0.65,
      peak: peak * 0.24,
      filter: { type: 'lowpass', frequency: 420, q: 0.7 },
    }),
  ],
});

const feltKick = (peak = 0.28) => defineCue({
  gain: 1.0,
  room: 0.0,
  layers: [
    tone({
      frequency: 112,
      glideTo: 48,
      glideTime: 0.065,
      waveform: 'sine',
      attack: 0.002,
      decay: 0.21,
      peak,
    }),
    knock(135, { decay: 0.032, peak: peak * 0.28 }),
    thud(150, { decay: 0.06, peak: peak * 0.16 }),
  ],
});

const airSweep = (from, to, opts = {}) => defineCue({
  gain: 1.0,
  room: 0.4,
  effects: [warmRoom],
  layers: [air(from, to, opts)],
});

const brushHat = (peak = 0.048, decay = 0.032, pan = 0.12) => defineCue({
  gain: 1.0,
  room: 0.4,
  effects: [warmRoom],
  layers: [
    noise({
      color: 'pink',
      type: 'highpass',
      frequency: 5600,
      q: 0.6,
      attack: 0.001,
      decay,
      peak,
      pan,
    }),
  ],
});

const softClapRim = (peak = 0.095) => defineCue({
  gain: 1.0,
  room: 0.6,
  effects: [warmRoom],
  layers: [
    knock(340, { decay: 0.028, peak: peak * 0.72 }),
    noise({ color: 'pink', type: 'bandpass', frequency: 1900, q: 1.1, attack: 0.001, decay: 0.035, peak: peak * 0.65 }),
    noise({ color: 'white', type: 'bandpass', frequency: 3400, q: 0.9, attack: 0.001, decay: 0.025, peak: peak * 0.35, offset: 0.008 }),
  ],
});

// Tactile mechanical keycap press using ruido impact()
const mechanicalKey = (pitchShift = 0, peak = 0.22) => defineCue({
  gain: 1.0,
  room: 0.0,
  layers: [
    impact({
      peak,
      pitch: pitchShift,
      seed: 17 + Math.abs(Math.round(pitchShift * 3)),
      contact: 0.00022,
      coherence: 0.42,
      hits: [
        {
          at: 0,
          bands: [
            [180, -18, 0.042],
            [620, -7, 0.020],
            [1650, 0, 0.008],
            [3800, -10, 0.005],
            [8200, -24, 0.003],
          ],
        },
        {
          at: 0.008,
          bands: [
            [520, -16, 0.024],
            [1450, -10, 0.011],
            [3600, -18, 0.004],
          ],
        },
      ],
    }),
  ],
});

// Warm rising chime when recording begins
const recStartChime = defineCue({
  gain: 1.0,
  room: 0.0,
  effects: [studioHall],
  layers: [
    ...struck({ frequency: N.C5, material: 'marimba', decay: 0.35, peak: 0.12, hardness: 1400, contact: 0.03 }),
    ...struck({ frequency: N.G5, material: 'glass', decay: 0.55, peak: 0.09, offset: 0.068, hardness: 0, shimmer: 4 }),
  ],
});

// Sparkle AI polish sweep
const polishSparkle = defineCue({
  gain: 1.0,
  room: 0.0,
  effects: [studioHall, softEcho],
  layers: [
    air(750, 3400, { attack: 0.08, decay: 0.42, peak: 0.095, pan: -0.1 }),
    fm({ frequency: N.A5, ratio: 2, index: 1.6, indexTo: 0.2, indexTime: 0.38, decay: 0.48, peak: 0.075, offset: 0.06, pan: -0.25 }),
    fm({ frequency: N.C6, ratio: 2, index: 1.4, indexTo: 0.2, indexTime: 0.45, decay: 0.56, peak: 0.07, offset: 0.16, pan: 0.15 }),
    ...struck({ frequency: N.E5 * 2, material: 'glass', decay: 0.65, peak: 0.05, offset: 0.26, hardness: 0, shimmer: 5, pan: 0.3 }),
  ],
});

// Clean landing chime when AI polish completes / badge locks
const finishChime = defineCue({
  gain: 1.0,
  room: 0.0,
  effects: [studioHall],
  layers: [
    ...struck({ frequency: N.A5, material: 'glass', decay: 0.42, peak: 0.10, hardness: 1800, contact: 0.03, pan: -0.12 }),
    ...struck({ frequency: N.C6, material: 'glass', decay: 0.72, peak: 0.09, offset: 0.075, hardness: 0, shimmer: 4, pan: 0.14 }),
  ],
});

// Big warm FM bell + marimba chord for the Vox outro resolution
const finaleChord = defineCue({
  gain: 1.0,
  room: 0.0,
  effects: [studioHall],
  layers: [
    tone({ frequency: N.F2, waveform: 'sine', attack: 0.03, decay: 2.8, peak: 0.22 }),
    fm({ frequency: N.F3, ratio: 1, index: 0.6, indexTo: 0.1, indexTime: 2.4, attack: 0.04, decay: 2.6, peak: 0.10, pan: -0.3 }),
    fm({ frequency: N.C4, ratio: 2, index: 1.1, indexTo: 0.15, indexTime: 2.0, attack: 0.05, decay: 2.4, peak: 0.075, offset: 0.03, pan: 0.25 }),
    fm({ frequency: N.E4, ratio: 2, index: 1.2, indexTo: 0.15, indexTime: 2.1, attack: 0.06, decay: 2.4, peak: 0.068, offset: 0.06, pan: -0.2 }),
    fm({ frequency: N.G4, ratio: 2, index: 1.0, indexTo: 0.1, indexTime: 2.2, attack: 0.07, decay: 2.5, peak: 0.062, offset: 0.09, pan: 0.35 }),
    ...struck({ frequency: N.A4, material: 'bell', decay: 2.6, peak: 0.055, offset: 0.12, hardness: 1200, contact: 0.015, pan: -0.1 }),
    ...struck({ frequency: N.C5, material: 'marimba', decay: 1.5, peak: 0.085, offset: 0.15, hardness: 1000, contact: 0.015, pan: 0.15 }),
    ...struck({ frequency: N.E5, material: 'glass', decay: 2.2, peak: 0.048, offset: 0.22, hardness: 0, shimmer: 6, pan: 0.0 }),
  ],
});

// Register custom Vox sound theme extending ruido's warm wood theme
export const voxTheme = defineTheme({
  name: 'vox-launch',
  extends: wood,
  space: warmRoom,
  cues: {
    tap: plastic.cues.tap,
    success: finishChime,
    notify: recStartChime,
    polish: polishSparkle,
    finale: finaleChord,
  },
});

// Full 20-second event schedule synced frame-accurately to the visual timeline (120 BPM)
export function getScoreEvents() {
  const events = [];
  const add = (t, cue, opts = {}) => events.push({ t, cue, opts });

  // --- Scene 1: 0.0s - 2.5s (Bar 1: Meet Vox) ---
  add(0.06, feltPadChord([N.F3, N.A3, N.C4, N.E4, N.G4], 2.1, 0.055, 1080));
  add(0.18, feltKick(0.16));
  add(0.22, warmBassNote(N.F2, 0.9, 0.18));
  // Brand icon pulse + tagline bell shimmer
  add(0.50, marimbaNote(N.C5, 0.085, 0.38, -0.18, 950));
  add(0.75, marimbaNote(N.E5, 0.072, 0.36, 0.16, 950));
  add(1.00, marimbaNote(N.A4, 0.095, 0.42, -0.05, 1050));
  add(1.38, marimbaNote(N.C5, 0.075, 0.30, 0.22, 1100)); // "100% OFFLINE" pill pop

  // --- Scene 2: 2.5s - 5.8s (Bar 2 & 3: Shortcut -> Notch HUD) ---
  add(2.45, airSweep(420, 1450, { attack: 0.06, decay: 0.28, peak: 0.06 }));
  add(2.50, feltPadChord([N.D3, N.F3, N.A3, N.C4, N.E4], 2.6, 0.055, 1180));
  add(2.50, warmBassNote(N.D3 * 0.5, 0.8, 0.19));

  // Tactile mechanical keycap presses: Ctrl + Shift + Space
  add(3.20, mechanicalKey(-2, 0.24));
  add(3.32, mechanicalKey(0, 0.23));
  add(3.44, mechanicalKey(-5, 0.28)); // Spacebar slightly deeper

  // Floating Notch HUD pops & starts recording
  add(3.62, recStartChime);
  add(4.00, feltKick(0.24));
  add(4.25, brushHat(0.038, 0.028, 0.18));
  add(4.50, softClapRim(0.075));
  add(4.75, brushHat(0.036, 0.028, -0.15));
  // Mode pills slide click
  add(4.65, mechanicalKey(4, 0.14));
  add(5.00, feltKick(0.25));
  add(5.00, marimbaNote(N.F4, 0.11, 0.32, -0.2));
  add(5.25, marimbaNote(N.A4, 0.10, 0.30, 0.12));
  add(5.50, marimbaNote(N.C5, 0.11, 0.32, 0.24));
  add(5.50, softClapRim(0.078));
  add(5.75, brushHat(0.042, 0.03, 0.2));

  // --- Scene 3: 5.8s - 10.6s (Bars 3.5-5: Live Vox Studio Bento + AI Polish) ---
  add(5.85, airSweep(600, 1900, { attack: 0.04, decay: 0.24, peak: 0.055 }));
  add(6.00, feltPadChord([N.Bb2, N.F3, N.A3, N.D4, N.F4], 1.85, 0.058, 1260));
  add(6.00, warmBassNote(N.Bb2, 0.45, 0.24));
  add(6.00, feltKick(0.27));
  add(6.25, brushHat(0.044, 0.028, 0.15));
  add(6.50, softClapRim(0.088));
  add(6.50, marimbaNote(N.D5, 0.11, 0.34, -0.22));
  add(6.75, brushHat(0.046, 0.032, -0.18));
  add(6.75, marimbaNote(N.A4, 0.095, 0.32, 0.18));
  add(7.00, feltKick(0.27));
  add(7.00, warmBassNote(N.Bb2, 0.36, 0.21));
  add(7.25, brushHat(0.044, 0.026, 0.14));
  add(7.25, marimbaNote(N.F4, 0.095, 0.30, -0.12));
  add(7.50, softClapRim(0.085));
  add(7.50, marimbaNote(N.C5, 0.105, 0.32, 0.15));

  // Cursor clicks "Polish" button at 7.75s -> sparkle sweep -> clean text lands at 8.55s
  add(7.75, mechanicalKey(2, 0.21));
  add(7.86, polishSparkle);

  add(8.00, feltPadChord([N.C3, N.G3, N.A3, N.D4, N.E4], 2.2, 0.056, 1320));
  add(8.00, warmBassNote(N.C3, 0.50, 0.24));
  add(8.00, feltKick(0.26));
  add(8.25, brushHat(0.045, 0.03, 0.16));
  add(8.50, softClapRim(0.086));
  add(8.55, finishChime); // Clean AI-polished transcript confirmed!
  add(8.75, brushHat(0.042, 0.028, -0.16));
  add(9.00, feltKick(0.26));
  add(9.00, warmBassNote(N.C3, 0.42, 0.21));
  add(9.25, marimbaNote(N.G4, 0.105, 0.30, -0.22));
  add(9.50, softClapRim(0.082));
  add(9.50, marimbaNote(N.C5, 0.10, 0.30, 0.2));
  add(9.75, marimbaNote(N.E5, 0.095, 0.30, 0.05));
  add(10.00, feltKick(0.26));
  add(10.25, brushHat(0.045, 0.03, 0.18));
  add(10.45, airSweep(500, 1800, { attack: 0.05, decay: 0.22, peak: 0.055 }));

  // --- Scene 4: 10.6s - 14.0s (Bars 5.5-7: 38 Model Packs Cascade) ---
  add(10.60, feltPadChord([N.F3, N.A3, N.C4, N.E4, N.G4], 1.75, 0.056, 1340));
  add(10.60, warmBassNote(N.F2, 0.48, 0.24));
  add(10.60, feltKick(0.28));

  // Upbeat marimba cascade synced to each of the 8 pack tiles landing
  const packNotes = [N.F4, N.A4, N.C5, N.D5, N.E5, N.F5, N.G5, N.A5];
  packNotes.forEach((f, i) => {
    const pan = ((i % 4) - 1.5) * 0.28;
    add(10.82 + i * 0.125, marimbaNote(f, 0.092, 0.28, pan, 1350));
  });

  add(11.10, softClapRim(0.09));
  add(11.35, brushHat(0.048, 0.028, 0.2));
  add(11.60, feltKick(0.27));
  add(11.60, warmBassNote(N.F2, 0.40, 0.22));
  add(11.85, brushHat(0.046, 0.028, -0.2));
  add(12.10, softClapRim(0.092));

  add(12.20, feltPadChord([N.G2, N.D3, N.F3, N.Bb3, N.A4], 1.7, 0.058, 1300));
  add(12.20, warmBassNote(N.G2, 0.48, 0.25));
  add(12.20, feltKick(0.28));
  add(12.45, marimbaNote(N.Bb4, 0.105, 0.30, -0.2));
  add(12.70, marimbaNote(N.D5, 0.105, 0.30, 0.18));
  add(12.70, softClapRim(0.092));
  add(12.95, marimbaNote(N.F5, 0.10, 0.30, 0.0));
  add(13.20, feltKick(0.28));
  add(13.20, warmBassNote(N.G2, 0.40, 0.23));
  add(13.45, marimbaNote(N.G5, 0.10, 0.32, 0.22));
  add(13.70, softClapRim(0.09));
  add(13.85, brushHat(0.052, 0.032, -0.15));

  // --- Scene 5: 14.0s - 16.8s (Bars 7-8.4: 3 Hero Stat Cards) ---
  add(14.00, feltPadChord([N.Bb2, N.F3, N.A3, N.C4, N.D4], 2.2, 0.062, 1380));
  add(14.00, warmBassNote(N.Bb2, 0.52, 0.26));

  // Card 1: 3.8x faster
  add(14.18, feltKick(0.30));
  add(14.18, marimbaNote(N.D5, 0.125, 0.38, -0.35, 1350));
  // Card 2: 0 ms cloud latency
  add(14.52, feltKick(0.29));
  add(14.52, marimbaNote(N.F5, 0.125, 0.38, 0.0, 1400));
  // Card 3: 30.7 MiB engine
  add(14.86, feltKick(0.31));
  add(14.86, marimbaNote(N.A5, 0.12, 0.42, 0.35, 1450));

  add(15.20, softClapRim(0.09));
  add(15.45, brushHat(0.048, 0.03, 0.18));
  add(15.70, feltKick(0.26));
  add(15.70, warmBassNote(N.C3, 0.65, 0.24));
  add(15.70, marimbaNote(N.G4, 0.11, 0.34, -0.15));
  add(16.00, feltPadChord([N.C3, N.G3, N.Bb3, N.D4, N.E4], 1.15, 0.058, 1280));
  add(16.20, marimbaNote(N.C5, 0.105, 0.34, 0.12));
  add(16.45, airSweep(650, 2600, { attack: 0.18, decay: 0.55, peak: 0.075 }));

  // --- Scene 6: 16.8s - 20.0s (Bars 8.5-10: Vox Finale Hold) ---
  add(17.00, finaleChord);
  add(17.00, feltKick(0.22));
  add(18.00, marimbaNote(N.C5, 0.068, 0.65, -0.15, 850));
  add(18.45, marimbaNote(N.G5, 0.052, 0.72, 0.18, 820));

  return events;
}

// Render the entire 20.0s stereo soundtrack offline via ruido's renderToBuffer()
export async function renderVoxSoundtrack({ duration = 20.0, sampleRate = 48000 } = {}) {
  const totalFrames = Math.ceil(duration * sampleRate);
  const mixL = new Float32Array(totalFrames);
  const mixR = new Float32Array(totalFrames);

  const events = getScoreEvents();

  for (let i = 0; i < events.length; i++) {
    const ev = events[i];
    const buf = await renderToBuffer(ev.cue, {
      theme: voxTheme,
      sampleRate,
      seed: 1000 + i * 37,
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

  // Gentle fade-in (40ms) and smooth outro fade-out (18.6s -> 19.92s)
  const fadeInLen = Math.floor(0.04 * sampleRate);
  const fadeOutStart = Math.floor(18.6 * sampleRate);
  const fadeOutEnd = Math.floor(19.92 * sampleRate);
  for (let s = 0; s < totalFrames; s++) {
    let env = 1.0;
    if (s < fadeInLen) env *= s / fadeInLen;
    if (s > fadeOutStart) {
      const p = Math.min(1, (s - fadeOutStart) / (fadeOutEnd - fadeOutStart));
      env *= Math.cos(p * Math.PI * 0.5) ** 1.3;
    }
    if (s >= fadeOutEnd) env = 0;
    mixL[s] *= env;
    mixR[s] *= env;
  }

  // Find peak and normalize cleanly to -1.2 dBFS with gentle soft-knee tanh safety
  let peak = 0;
  for (let s = 0; s < totalFrames; s++) {
    const al = Math.abs(mixL[s]);
    const ar = Math.abs(mixR[s]);
    if (al > peak) peak = al;
    if (ar > peak) peak = ar;
  }
  const targetPeak = 0.87;
  const gain = peak > 0.001 ? targetPeak / peak : 1.0;

  // Return 16-bit PCM WAV bytes
  const numChannels = 2;
  const bytesPerSample = 2;
  const dataSize = totalFrames * numChannels * bytesPerSample;
  const buffer = new ArrayBuffer(44 + dataSize);
  const view = new DataView(buffer);

  const writeStr = (off, str) => {
    for (let i = 0; i < str.length; i++) view.setUint8(off + i, str.charCodeAt(i));
  };
  writeStr(0, 'RIFF');
  view.setUint32(4, 36 + dataSize, true);
  writeStr(8, 'WAVE');
  writeStr(12, 'fmt ');
  view.setUint32(16, 16, true);
  view.setUint16(20, 1, true); // PCM
  view.setUint16(22, numChannels, true);
  view.setUint32(24, sampleRate, true);
  view.setUint32(28, sampleRate * numChannels * bytesPerSample, true);
  view.setUint16(32, numChannels * bytesPerSample, true);
  view.setUint16(34, 16, true);
  writeStr(36, 'data');
  view.setUint32(40, dataSize, true);

  let offset = 44;
  for (let s = 0; s < totalFrames; s++) {
    const l = Math.tanh(mixL[s] * gain * 1.05) / Math.tanh(1.05);
    const r = Math.tanh(mixR[s] * gain * 1.05) / Math.tanh(1.05);
    view.setInt16(offset, Math.max(-32767, Math.min(32767, Math.round(l * 32767))), true);
    view.setInt16(offset + 2, Math.max(-32767, Math.min(32767, Math.round(r * 32767))), true);
    offset += 4;
  }

  return {
    wavBytes: new Uint8Array(buffer),
    peak,
    gain,
    eventCount: events.length,
    sampleRate,
    duration,
  };
}
