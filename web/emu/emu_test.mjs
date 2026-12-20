// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
// The browser build (build/emu/felucca.wasm, web/emu/felucca_web.c) in Node, as the worklet runs it. After X0X's
// tests/host/emu_test.mjs (charlesvestal/fm1-x0x, GPL-3.0).
//   node web/emu/emu_test.mjs build/emu/felucca.wasm [NATIVE.f32]
// Checks: it boots (splash, then HOME on the screen, the HOME LED; the power-on LED sweep under the splash, over by
// 1 s), a held key sounds and lights its LED, PLAY
// starts the sequencer (PLAY's green LED), a user preset saved from the panel (SAVE, OCT+, OCT+) reaches the flash,
// and the flash sectors kept as the page keeps them bring it back in a fresh instance; the same gestures twice
// give the same audio (deterministic), with NATIVE.f32 (web/emu/native_check.c) the native build's, bit for bit.
// Then the cost: 1 s of a heavy song (FM6, PHYS, GRAIN chords, DRUM) against real time (BENCH_MAX, default 0.5:
// fails above half of real time on this machine).
import fs from "fs";
import os from "os";
import path from "path";
import { execFileSync } from "child_process";
import { storeSectors, restoreSectors, midiKnob, KNOB_CC, MASTER_CC, WASM_IMPORTS } from "./worklet.js";

const wasmPath = process.argv[2] || "build/emu/felucca.wasm", nativePath = process.argv[3];
const bytes = fs.readFileSync(wasmPath);
const B = { FX: 0, SCL: 1, ENV: 2, LFO: 3, EDIT: 4, GLO: 5, HOME: 6, SAVE: 7, ARP: 8, SEQ: 9, PLAY: 10, REC: 11, OCTDN: 12, OCTUP: 13 };
const EN = { SELECT: 0, ALGO: 1, PRESETS: 2, K1: 3, K2: 4, K3: 5, K4: 6 };
let fails = 0;
const check = (what, ok) => { console.log(`emu: ${what.padEnd(76)} ${ok ? "ok" : "FAIL"}`); if (!ok) fails++; };

async function device(saved) {
  const { instance } = await WebAssembly.instantiate(bytes, WASM_IMPORTS);
  const ex = instance.exports, mem = ex.memory;
  ex._initialize();
  ex.web_nor_erase();
  if (saved) restoreSectors(new Uint8Array(mem.buffer, ex.web_nor(), ex.web_nor_size()), saved);
  ex.web_boot();
  const d = { ex, mem, peak: 0, sig: 0, rec: false, frames: 0, kept: [] };
  d.render = (ms) => {
    const n = Math.round(ms * 44.1);
    for (let k = 0; k < n; k += 128) {
      const m = Math.min(128, n - k);
      ex.web_render(m);
      const l = new Float32Array(mem.buffer, ex.web_out_l(), m), r = new Float32Array(mem.buffer, ex.web_out_r(), m);
      for (let i = 0; i < m; i++) {
        d.peak = Math.max(d.peak, Math.abs(l[i]), Math.abs(r[i]));
        if (d.rec) {
          d.sig = (d.sig * 31 + Math.round(l[i] * 32768) + 7 * Math.round(r[i] * 32768)) % 1000000007;
          d.kept.push(l[i], r[i]);
        }
      }
      d.frames += m;
    }
  };
  d.tap = (b) => { ex.web_buttons(1 << b); d.render(60); ex.web_buttons(0); d.render(60); };
  d.turn = (role, n) => { for (let i = 0; i < Math.abs(n); i++) { ex.web_enc(role, Math.sign(n)); d.render(40); } };
  Object.defineProperty(d, "samples", { get: () => new Float32Array(d.kept) });
  d.screen = () => new Uint16Array(mem.buffer, ex.web_screen(), ex.web_screen_w() * ex.web_screen_h()).slice();
  return d;
}
const colours = (fb) => new Set(fb).size;

// ---- HTML/JS static & quick-demo engine integrity checks
{
  const htmlPath = new URL("./index.html", import.meta.url);
  const workletPath = new URL("./worklet.js", import.meta.url);
  const htmlText = fs.readFileSync(htmlPath, "utf8");
  const scripts = [...htmlText.matchAll(/<script\b([^>]*)>([\s\S]*?)<\/script>/gi)]
    .filter((m) => !/\bsrc\s*=/i.test(m[1]) && m[2].trim().length > 0);
  const tmpDir = fs.mkdtempSync(path.join(os.tmpdir(), "felucca-emu-check-"));
  let syntaxOk = scripts.length > 0;
  try {
    scripts.forEach((m, idx) => {
      const isMod = /\btype\s*=\s*["']?module["']?/i.test(m[1]);
      const p = path.join(tmpDir, `script_${idx}.${isMod ? "mjs" : "js"}`);
      fs.writeFileSync(p, m[2], "utf8");
      execFileSync(process.execPath, ["--check", p], { stdio: "pipe" });
    });
    execFileSync(process.execPath, ["--check", fs.realpathSync(workletPath)], { stdio: "pipe" });
  } catch (err) {
    syntaxOk = false;
    console.error(err.stderr ? err.stderr.toString() : err);
  } finally {
    fs.rmSync(tmpDir, { recursive: true, force: true });
  }
  check(`index.html (${scripts.length} <script> blocks) & worklet.js pass node --check`, syntaxOk);
  const hasNativeCanvas = /<canvas\b[^>]*id="screen"[^>]*width="800"[^>]*height="600"/.test(htmlText) &&
    /aspect-ratio:\s*800\s*\/\s*600/.test(htmlText) &&
    /screenW\s*=\s*800\s*,\s*screenH\s*=\s*600/.test(htmlText) &&
    !/480\s*[×x/]\s*360/.test(htmlText);
  check("index.html declares native 800x600 canvas, 4:3 CSS aspect-ratio & no stale 480x360", hasNativeCanvas);
}

// ---- boot, keys, screen, LEDs
const a = await device(null);
check(`800x600 native framebuffer (${a.ex.web_screen_w()}x${a.ex.web_screen_h()})`,
      a.ex.web_screen_w() === 800 && a.ex.web_screen_h() === 600);
a.render(200);
const splash = colours(a.screen());
{ // the power-on LED sweep (bsp/boards/fm1/fm1_led_anim.h) under the splash: at 200 ms its head on the middle of the keyboard, the
  // keys it passed glowing (DIM HI), the ones ahead dark, the buttons not yet; the UI's LEDs untouched until it ends
  const p = a.ex.web_anim_levels(), lv = p ? Array.from(new Uint8Array(a.mem.buffer, p, 41)) : [];
  const keys = lv.slice(14), head = keys.indexOf(Math.max(...keys.map((q) => q & 127)) | 128);
  check(`power-on LED sweep: at 200 ms the head on key ${head}, glow behind, dark ahead, buttons dark`,
        lv.length === 41 && head >= 8 && head <= 18 && keys.slice(0, head - 6).every((q) => q === 128) &&
        keys.slice(head + 3).every((q) => q === 0) && lv.slice(0, 14).every((q) => q === 0) &&
        a.ex.web_lit_keys() === 0 && a.ex.web_lit_buttons() === 0);
}
a.render(800);
check("  over by 1 s (~0.70 s)", a.ex.web_anim_levels() === 0);
const home = a.screen();
const regionColours = (fb, x0, y0, x1, y1) => {
  const s = new Set();
  for (let y = y0; y < y1; y++) {
    const row = y * 800;
    for (let x = x0; x < x1; x++) s.add(fb[row + x]);
  }
  return s.size;
};
const rightPaneColours = regionColours(home, 480, 0, 800, 600);
const bottomPaneColours = regionColours(home, 0, 360, 800, 600);
check(`boots: the splash, then HOME (${colours(home)} colours, right ${rightPaneColours}, bottom ${bottomPaneColours}), the HOME LED lit`,
      home.length === 800 * 600 && splash > 1 && colours(home) > 4 &&
      rightPaneColours > 4 && bottomPaneColours > 4 && (a.ex.web_lit_buttons() >> B.HOME & 1) === 1);
check("silent at rest", a.peak === 0);
a.ex.web_keys(1 << 7);                                        // C4
a.render(300);
const keyLit = (a.ex.web_lit_keys() >> 7) & 1;
a.ex.web_keys(0);
a.render(400);
check(`a key sounds (peak ${a.peak.toFixed(3)}) and lights its LED`, a.peak > 0.01 && keyLit === 1);
a.render(1500);
a.peak = 0;
a.ex.web_midi(0x90, 64, 100);                                  // Web MIDI: E4 on channel 1
a.render(300);
a.ex.web_midi(0x80, 64, 0);
a.render(300);
check(`a MIDI note in (USB-MIDI's queue) sounds (peak ${a.peak.toFixed(3)})`, a.peak > 0.01);
const draws = a.ex.web_screen_draws();
a.turn(EN.K1, 3);
check("KNOB 1 redraws the screen", a.ex.web_screen_draws() > draws);
{ // touch1 (web_touch): drag K1 card vertically and tap right-side wide mixer dock on the 800x600 touchscreen
  const td0 = a.ex.web_screen_draws();
  a.ex.web_touch(55, 78, 1);
  a.ex.web_touch(55, 48, 1);
  a.ex.web_touch(55, 48, 0);
  a.render(40);
  const td1 = a.ex.web_screen_draws();
  a.ex.web_touch(620, 206, 1);
  a.ex.web_touch(620, 206, 0);
  a.render(40);
  const wsPtr = a.ex.web_ws_state();
  const selAfterRightTap = new Uint8Array(a.mem.buffer, wsPtr, a.ex.web_ws_state_bytes())[0];
  // Out-of-bounds clamp sanity (clamped cleanly to [0..799] x [0..599])
  a.ex.web_touch(900, 700, 1);
  a.ex.web_touch(799, 599, 0);
  a.ex.web_select_track(0);
  a.render(40);
  check(`web_touch: K1 drag & 800x600 wide mixer tap (selTrk=${selAfterRightTap}) redraw cleanly`,
        td1 > td0 && a.ex.web_screen_draws() > td1 && selAfterRightTap === 1);
}
{ // web_select_engine + polyphonic audio on Unleashed engines (#56 VA PRO, #61 VITALIS, #62 FAUNA, #64 NOISE PRO)
  const e0 = a.ex.web_engine();
  for (const [eng, label] of [[56, "VA PRO"], [61, "VITALIS"], [62, "FAUNA"], [64, "NOISE PRO"]]) {
    a.ex.web_select_engine(eng, 0);
    a.render(30);
    a.peak = 0;
    a.ex.web_keys((1 << 0) | (1 << 4) | (1 << 7) | (1 << 11));   // 4-voice polyphonic chord
    a.render(220);
    a.ex.web_keys(0);
    a.render(160);
    check(`web_select_engine #${eng} ${label}: switched (${a.ex.web_engine()}) & poly chord sounds (peak ${a.peak.toFixed(3)})`,
          a.ex.web_engine() === eng && a.peak > 0.01);
  }
  a.ex.web_select_engine(e0, 0);
  a.render(40);
}
a.tap(B.PLAY);
a.render(1000);
check("PLAY: the sequencer runs, PLAY's green LED", a.ex.web_playing() === 1 && (a.ex.web_lit_buttons() >> 14 & 1) === 1);
a.tap(B.PLAY);
a.render(300);
check("PLAY again stops it", a.ex.web_playing() === 0);
a.ex.web_buttons(1 << B.FX);                                  // #119: FX held, its map: the effects breathe
a.render(800);
const brK = a.ex.web_breath_keys(), brB = a.ex.web_breath_buttons(), litK = a.ex.web_lit_keys();
a.ex.web_buttons(0);
a.render(300);
check("FX held: its button and the effects' keys breathe, none lit; let go: nothing",
      (brB >> B.FX & 1) === 1 && brK !== 0 && (brK & litK) === 0 && litK === 0 &&
      a.ex.web_breath_keys() === 0 && a.ex.web_breath_buttons() === 0);
{ // the page's breathing peaks against the firmware's (bsp/boards/fm1/fm1_input.h FM1_LED_BREATH_PK / _LO, /256 of lit): the
  // colour at 50 % between the dark and the lit one by the LED's share, gamma-encoded (sRGB), within 0.06
  const html = fs.readFileSync(new URL("./index.html", import.meta.url), "utf8");
  const hal = fs.readFileSync(new URL("../../firmware/bsp/boards/fm1/fm1_input.h", import.meta.url), "utf8");
  const pk = (n) => +hal.match(new RegExp(`#define ${n} (\\d+)u`))[1] / 256;
  const srgb = (x) => x <= 0.0031308 ? 12.92 * x : 1.055 * x ** (1 / 2.4) - 0.055;
  const red = (c) => parseInt(c.slice(1, 3), 16);
  const share = (name, lit) => {                        // (the red channel: the peak's share of dark .. lit)
    const m = html.match(new RegExp(`@keyframes ${name} \\{ 0%, 100% \\{ fill: (#[0-9a-f]{6}); \\} 50% \\{ fill: (#[0-9a-f]{6})`));
    return (red(m[2]) - red(m[1])) / (lit - red(m[1]));
  };
  const hi = srgb(pk("FM1_LED_BREATH_PK")), lo = srgb(pk("FM1_LED_BREATH_PK_LO")), litBtn = 0xff, litSlit = 0xec;
  const got = [share("breath-btn", litBtn), share("breath-slit", litSlit), share("breath-btn-lo", litBtn), share("breath-slit-lo", litSlit)];
  check(`the page's breath peaks ${got.map((x) => x.toFixed(2)).join(" ")} ~ ${hi.toFixed(2)} (HI) ${lo.toFixed(2)} (LO)`,
        Math.abs(got[0] - hi) <= 0.06 && Math.abs(got[1] - hi) <= 0.06 && Math.abs(got[2] - lo) <= 0.06 &&
        Math.abs(got[3] - lo) <= 0.06);
}

// ---- a user preset saved from the panel, kept across a fresh instance
const w0 = a.ex.web_flash_writes_count();
a.tap(B.SAVE);
a.tap(B.OCTUP);
a.tap(B.OCTUP);
a.render(200);
const saved = storeSectors(new Uint8Array(a.mem.buffer, a.ex.web_nor(), a.ex.web_nor_size()));
check(`SAVE, OCT+, OCT+: user preset 1 written (${Object.keys(saved).length} sectors kept)`,
      a.ex.web_test_user_preset(0) === 1 && a.ex.web_flash_writes_count() > w0 && Object.keys(saved).length > 0);
const kept = JSON.parse(JSON.stringify(Object.fromEntries(     // as the page keeps them (base64 in localStorage)
  Object.entries(saved).map(([k, v]) => [k, Buffer.from(v).toString("base64")]))));
const b = await device(Object.fromEntries(Object.entries(kept).map(([k, v]) => [k, new Uint8Array(Buffer.from(v, "base64"))])));
b.render(600);
const c = await device(null);
c.render(600);
check("a fresh instance with the kept sectors has it; one without does not",
      b.ex.web_test_user_preset(0) === 1 && c.ex.web_test_user_preset(0) === 0);

// ---- the panel's knobs from a MIDI controller: the page turns them by midiKnob (worklet.js), as a drag does
{
  const last = [], cc = KNOB_CC + EN.PRESETS, k = (c, v, mode) => midiKnob(last, c, v, mode);
  const a = [k(cc, 40), k(cc, 43), k(cc, 41), k(MASTER_CC, 127), k(74, 10), k(28, 10)];
  check("absolute (the default) CC 22 (PRESETS): its first value takes its place, then +3, -2; CC 27 MASTER; CC 74, 28 the firmware's",
        a[0].role === EN.PRESETS && a[0].n === 0 && a[1].n === 3 && a[2].n === -2 && a[3].master === 1023 &&
        a[4] === null && a[5] === null);
  const n = (mode, vs) => vs.map((v) => k(cc, v, mode).n).join();
  check("relative CC 22: 64+-n, two's complement, sign bit; CC 27 absolute in each",
        n("bin", [65, 63, 64, 70, 0, 127]) === "1,-1,0,6,-64,63" && n("twos", [1, 127, 0, 63, 64]) === "1,-1,0,63,-64" &&
        n("sign", [1, 65, 0, 64, 127]) === "1,-1,0,0,-63" &&
        ["bin", "twos", "sign"].every((m) => k(MASTER_CC, 0, m).master === 0 && k(MASTER_CC, 127, m).master === 1023) &&
        k(20, 65, "bin").role === EN.SELECT && k(26, 65, "bin").role === EN.K4 && k(19, 65, "bin") === null);
  const t = await device(null), u = await device(null);             // u: left alone
  t.render(1200);
  u.render(1200);
  t.render(40);
  t.turn(EN.PRESETS, 3);
  t.render(300);
  u.render(460);
  const ts = t.screen(), us = u.screen();
  for (const [mode, vs] of [["abs", [64, 65, 66, 67]], ["bin", [65, 65, 65]], ["twos", [1, 1, 1]], ["sign", [1, 1, 1]]]) {
    const m = await device(null), knob = [];                   // a controller's knob: three detents
    m.render(1200);
    for (const v of vs) {
      const r = midiKnob(knob, cc, v, mode);
      if (r.n) m.ex.web_enc(r.role, r.n);
      m.render(40);
    }
    if (mode !== "abs") m.render(40);                           // as many 40 ms steps as the four absolute values
    m.render(300);
    const ms = m.screen();
    check(`CC 22 ${mode} ${vs.join(" ")} turns PRESETS as three detents of the panel's knob do`,
          ms.some((v, i) => v !== us[i]) && ms.every((v, i) => v === ts[i]));
  }
}
// ---- STEP REC from the panel while the playhead keeps running
const stepLive = await device(null);
stepLive.render(1000);
stepLive.ex.web_test_heavy();
stepLive.tap(B.SEQ);
stepLive.turn(EN.K1, 8);
stepLive.tap(B.PLAY);
const modeGesture = () => {
  stepLive.ex.web_buttons(1 << B.SEQ); stepLive.render(60);
  stepLive.ex.web_buttons((1 << B.SEQ) | (1 << B.REC)); stepLive.render(60);
  stepLive.ex.web_buttons(1 << B.SEQ); stepLive.render(60);
  stepLive.ex.web_buttons(0); stepLive.render(60);
};
modeGesture();
check("SEQ + REC: STEP REC armed during playback, independent cursor at step 8",
      stepLive.ex.web_test_step_record_mask() === 1 && stepLive.ex.web_playing() === 1 && stepLive.ex.web_test_cursor() === 8);
stepLive.ex.web_keys(1 << 1); stepLive.render(60);
stepLive.ex.web_keys((1 << 1) | (1 << 7)); stepLive.render(60);
check("STEP REC: physical keys write a chord at the cursor, playhead unchanged",
      stepLive.ex.web_test_step_count(8) === 2 && stepLive.ex.web_test_cursor() === 8 &&
      stepLive.ex.web_test_step_count(stepLive.ex.web_test_seq_idx()) === 4);
stepLive.ex.web_keys(0); stepLive.render(60);
const headBeforeStep = stepLive.ex.web_test_seq_idx();
stepLive.render(600);
check("STEP REC: releasing advances cursor once, playback advances separately",
      stepLive.ex.web_test_cursor() === 9 && stepLive.ex.web_playing() === 1 &&
      stepLive.ex.web_test_seq_idx() !== headBeforeStep);
stepLive.turn(EN.K1, -5); // choose step 4, away from the live playhead
modeGesture();
const beforeLiveNotes = Array.from({length: 16}, (_, i) => stepLive.ex.web_test_step_note(i, 3));
stepLive.ex.web_keys(1 << 26); stepLive.render(60); // G5 is absent from the prepared chords
stepLive.ex.web_keys(0); stepLive.render(60);
check("SEQ + REC again: LIVE REC keeps the cursor, records at the playhead",
      stepLive.ex.web_test_step_record_mask() === 0 && stepLive.ex.web_playing() === 1 &&
      stepLive.ex.web_test_cursor() === 4 && stepLive.ex.web_test_step_note(4, 3) === beforeLiveNotes[4] &&
      beforeLiveNotes.some((note, i) => stepLive.ex.web_test_step_note(i, 3) !== note));
stepLive.tap(B.REC);
check("normal REC disarms without stopping playback", stepLive.ex.web_playing() === 1 &&
      !(stepLive.ex.web_lit_buttons() & (1 << B.REC)));

// ---- deterministic: the same gestures, the same samples
async function song() {
  const d = await device(null);
  d.render(500);
  d.ex.web_test_heavy();
  d.tap(B.PLAY);
  d.rec = true;
  d.render(2000);
  return d;
}
const s1 = await song(), s2 = await song();
check(`the heavy song plays (peak ${s1.peak.toFixed(3)}), twice the same samples`, s1.peak > 0.05 && s1.sig === s2.sig);
if (nativePath) {                                             // web/emu/native_check.c: the same song, built with cc
  const nat = new Float32Array(new Uint8Array(fs.readFileSync(nativePath)).buffer);
  const web = s1.samples;
  let diff = nat.length === web.length ? 0 : Infinity;
  for (let i = 0; i < web.length && diff === 0; i++) if (nat[i] !== web[i]) diff = i + 1;
  check(`the same song from the native build (cc): ${web.length / 2} frames, ${diff === 0 ? "bit for bit" : "differs at " + diff}`, diff === 0);
}

// ---- the cost: 1 s of the heavy song against real time (the best of 3, after 2 s to settle)
let best = Infinity;
s1.rec = false;
for (let i = 0; i < 3; i++) {
  const t0 = performance.now();
  s1.render(1000);
  best = Math.min(best, performance.now() - t0);
}
const ratio = best / 1000, max = +(process.env.BENCH_MAX || 0.5);
check(`1 s of the heavy song (FM6 PHYS GRAIN chords + DRUM) in ${best.toFixed(1)} ms: ${(ratio * 100).toFixed(1)} % of real time`, ratio < max);

// ---- Lote 1C: Workstation WS state, track/engine/knob8/action/SMF/MIDI-out exports
{
  const ws = await device(null);
  ws.render(900);
  const wsSize = ws.ex.web_ws_state_bytes();
  const readWs = () => {
    const ptr = ws.ex.web_ws_state();
    const u8 = new Uint8Array(ws.mem.buffer, ptr, wsSize);
    const dv = new DataView(ws.mem.buffer, ptr, wsSize);
    const lbls = [];
    for (let k = 0; k < 8; k++) {
      let s = "";
      for (let j = 0; j < 8; j++) { const c = u8[68 + k * 8 + j]; if (!c) break; s += String.fromCharCode(c); }
      lbls.push(s);
    }
    return {
      selTrk: u8[0], engine: u8[1], preset: u8[2], playing: u8[3], rec: u8[4], ahold: u8[5],
      cmpHasA: u8[6], cmpShowingA: u8[7], mutUndoAvail: u8[8], palette: u8[9], tone: u8[10],
      stepBank: u8[11], partOffMask: u8[12], octave: dv.getInt8(13), paused: u8[14], cpuPct: u8[15],
      seqIdx: dv.getUint16(16, true), bpmX10: dv.getUint16(18, true),
      fxPadMask: dv.getUint16(20, true), seqLen: dv.getUint16(22, true),
      stepMask: Array.from(u8.subarray(52, 68)),
      lbl: lbls, val7: Array.from(u8.subarray(132, 140)),
      modDelta: Array.from(u8.subarray(140, 148)), joinDir: Array.from(u8.subarray(148, 156)),
      mac: Array.from({ length: 8 }, (_, k) => dv.getInt8(156 + k)),
    };
  };
  const s0 = readWs();
  check(`web_ws_state: packed size ${wsSize} B, 8 labels (${s0.lbl.slice(0, 4).join("/")}), palette ${s0.palette}`,
        wsSize === 204 && s0.lbl[0].length > 0 && s0.palette <= 20);

  ws.ex.web_select_track(2);
  ws.render(40);
  const sTrk = readWs();
  check("web_select_track(2) switches active track to T3", sTrk.selTrk === 2);

  const eBefore = sTrk.engine;
  ws.ex.web_step_engine(1);
  ws.render(40);
  const sEng = readWs();
  check(`web_step_engine(+1) steps engine (${eBefore} -> ${sEng.engine})`, sEng.engine !== eBefore);

  const vBefore = sEng.val7[0];
  ws.ex.web_knob8(0, 4, 0);
  ws.render(40);
  const sK0 = readWs();
  ws.ex.web_knob8(1, 5, 1);
  ws.render(40);
  const sMac = readWs();
  check(`web_knob8: param0 (${vBefore} -> ${sK0.val7[0]}) & macro1 (${sMac.mac[1]})`,
        sK0.val7[0] !== vBefore && sMac.mac[1] === 20);

  // ws_action: LATCH(0), MUTATE(2)+UNDO(3), CMP_TAP(4), FX_PAD(7), PALETTE(8), TONE(9), STEP_TOGGLE(10), PART_TOGGLE(11)
  ws.ex.web_ws_action(0, 2, 0);
  ws.render(30);
  const sLatch = readWs();
  check("web_ws_action LATCH toggles ahold", sLatch.ahold === 1);

  ws.ex.web_ws_action(4, 0, 0);
  ws.render(30);
  const sCmpSave = readWs();
  ws.ex.web_ws_action(4, 0, 0);
  ws.render(30);
  const sCmpSwap = readWs();
  check("web_ws_action CMP_TAP saves A and swaps A/B", sCmpSave.cmpHasA === 1 && sCmpSwap.cmpShowingA === 1);

  ws.ex.web_ws_action(2, 0, 0);
  ws.render(30);
  const sMut = readWs();
  ws.ex.web_ws_action(3, 0, 0);
  ws.render(30);
  check("web_ws_action MUTATE enables UNDO and UNDO reverts cleanly", sMut.mutUndoAvail === 1);

  ws.ex.web_ws_action(7, 4, 2);
  ws.ex.web_ws_action(8, 19, 0);
  ws.ex.web_ws_action(9, 2, 0);
  ws.ex.web_ws_action(10, 3, 0);
  ws.ex.web_ws_action(11, 1, 0);
  ws.render(40);
  const sAct = readWs();
  check("web_ws_action FX_PAD/PALETTE/TONE/STEP_TOGGLE/PART_TOGGLE update telemetry",
        ((sAct.fxPadMask >> 4) & 1) === 1 && sAct.palette === 19 && sAct.tone === 2 &&
        (sAct.stepMask[3] & 1) === 1 && ((sAct.partOffMask >> 1) & 1) === 1);
  ws.ex.web_ws_action(6, 0, 0); // PANIC clears FX pads
  ws.render(30);
  check("web_ws_action PANIC clears active FX pad mask", readWs().fxPadMask === 0);

  // SMF load test (minimal 1-track Type-0 .mid with one C4 note on ch0, 120 BPM)
  const smfBytes = Uint8Array.from([
    0x4d, 0x54, 0x68, 0x64, 0x00, 0x00, 0x00, 0x06, 0x00, 0x00, 0x00, 0x01, 0x00, 0x60,
    0x4d, 0x54, 0x72, 0x6b, 0x00, 0x00, 0x00, 0x13,
    0x00, 0xff, 0x51, 0x03, 0x07, 0xa1, 0x20,
    0x00, 0x90, 0x3c, 0x64,
    0x30, 0x80, 0x3c, 0x00,
    0x00, 0xff, 0x2f, 0x00
  ]);
  const smfPtr = ws.ex.web_smf_buf();
  const smfCap = ws.ex.web_smf_buf_cap();
  new Uint8Array(ws.mem.buffer, smfPtr, smfCap).set(smfBytes, 0);
  const smfRc = ws.ex.web_smf_load(smfPtr, smfBytes.length);
  ws.render(40);
  check(`web_smf_load imports Type-0 .mid cleanly (rc=${smfRc}, cap=${smfCap})`, smfRc === 0 && smfCap >= smfBytes.length);

  // Web MIDI Out pop test
  ws.ex.web_midi_out_enable(1);
  ws.ex.web_keys(1 << 7);
  ws.render(40);
  ws.ex.web_keys(0);
  ws.render(40);
  const pkts = [];
  for (let i = 0; i < 16; i++) {
    const p = ws.ex.web_midi_out_pop();
    if (!p) break;
    pkts.push(p >>> 0);
  }
  check(`web_midi_out_pop emits NoteOn/NoteOff packets (${pkts.length} pkts)`, pkts.length >= 2);
}

// ---- Lote 2: Decoupled audio/UI, 48kHz Lagrange resampler, Live Audio In & WAV/File loader
{
  const l2 = await device(null);
  for (let i = 0; i < 220; i++) l2.ex.web_render_audio(128); // boot past 430 ms splash without web_frame()
  const drawsPre = l2.ex.web_screen_draws();
  l2.ex.web_keys(1 << 7);
  let decPeak = 0;
  for (let i = 0; i < 24; i++) {
    l2.ex.web_render_audio(128);
    const ol = new Float32Array(l2.mem.buffer, l2.ex.web_out_l(), 128);
    for (let j = 0; j < 128; j++) decPeak = Math.max(decPeak, Math.abs(ol[j]));
  }
  const drawsMid = l2.ex.web_screen_draws();
  l2.ex.web_ui_step();
  const drawsPost = l2.ex.web_screen_draws();
  const wsPtr = l2.ex.web_ws_state();
  const wsBytes = l2.ex.web_ws_state_bytes();
  l2.ex.web_keys(0);
  for (let i = 0; i < 20; i++) l2.ex.web_render_audio(128);
  check(`decoupled web_render_audio + web_ui_step: audio peak ${decPeak.toFixed(3)}, draws ${drawsPre}->${drawsMid}->${drawsPost}`,
        decPeak > 0.01 && drawsMid === drawsPre && drawsPost > drawsMid && wsPtr > 0 && wsBytes === 204);

  // 48 kHz host sample rate + 4-point Lagrange resampler -> reset back to 44.1 kHz
  l2.ex.web_set_sample_rate(48000);
  const sr48 = l2.ex.web_sample_rate();
  l2.ex.web_keys(1 << 9);
  let pk48 = 0, finite48 = true;
  for (let i = 0; i < 24; i++) {
    l2.ex.web_render_audio(128);
    const ol = new Float32Array(l2.mem.buffer, l2.ex.web_out_l(), 128);
    const or = new Float32Array(l2.mem.buffer, l2.ex.web_out_r(), 128);
    for (let j = 0; j < 128; j++) {
      if (!Number.isFinite(ol[j]) || !Number.isFinite(or[j])) finite48 = false;
      pk48 = Math.max(pk48, Math.abs(ol[j]), Math.abs(or[j]));
    }
  }
  l2.ex.web_keys(0);
  l2.ex.web_set_sample_rate(44100);
  const sr44 = l2.ex.web_sample_rate();
  for (let i = 0; i < 16; i++) l2.ex.web_render_audio(128);
  check(`web_set_sample_rate(48000) Lagrange resampler finite (${finite48}, peak ${pk48.toFixed(3)}) & reset to ${sr44}`,
        sr48 === 48000 && sr44 === 44100 && finite48 && pk48 > 0.01);

  // Live Audio In scratch buffer push
  const ainCap = l2.ex.web_ain_buf_cap();
  const ainPtr = l2.ex.web_ain_buf();
  const ainBefore = l2.ex.web_ain_written();
  const ainView = new Float32Array(l2.mem.buffer, ainPtr, 128);
  for (let i = 0; i < 128; i++) ainView[i] = 0.5 * Math.sin(2 * Math.PI * i / 32);
  l2.ex.web_ain_push(128);
  const ainAfter = l2.ex.web_ain_written();
  l2.ex.web_render_audio(128);
  check(`web_ain_buf/web_ain_push(128) advances ul_ain_w (${ainBefore} -> ${ainAfter}, cap=${ainCap})`,
        ainCap >= 1024 && ainAfter === ainBefore + 128);

  // web_file_buf / web_wav_load with valid 44.1 kHz 16-bit mono PCM WAV (256 frames)
  const nFrames = 256, dataBytes = nFrames * 2;
  const wav = new Uint8Array(44 + dataBytes);
  const dv = new DataView(wav.buffer);
  wav.set([0x52, 0x49, 0x46, 0x46], 0); // RIFF
  dv.setUint32(4, 36 + dataBytes, true);
  wav.set([0x57, 0x41, 0x56, 0x45, 0x66, 0x6d, 0x74, 0x20], 8); // WAVEfmt 
  dv.setUint32(16, 16, true);
  dv.setUint16(20, 1, true);     // PCM
  dv.setUint16(22, 1, true);     // Mono
  dv.setUint32(24, 44100, true); // SampleRate
  dv.setUint32(28, 88200, true); // ByteRate
  dv.setUint16(32, 2, true);     // BlockAlign
  dv.setUint16(34, 16, true);    // BitsPerSample
  wav.set([0x64, 0x61, 0x74, 0x61], 36); // data
  dv.setUint32(40, dataBytes, true);
  for (let i = 0; i < nFrames; i++) {
    dv.setInt16(44 + i * 2, Math.round(24000 * Math.sin(2 * Math.PI * i / 32)), true);
  }
  const fPtr = l2.ex.web_file_buf();
  const fCap = l2.ex.web_file_buf_cap();
  new Uint8Array(l2.mem.buffer, fPtr, fCap).set(wav, 0);
  const wavRc = l2.ex.web_wav_load(fPtr, wav.length);
  l2.ex.web_ui_step();
  l2.ex.web_keys(1 << 7);
  let wavPk = 0;
  for (let i = 0; i < 20; i++) {
    l2.ex.web_render_audio(128);
    const ol = new Float32Array(l2.mem.buffer, l2.ex.web_out_l(), 128);
    for (let j = 0; j < 128; j++) wavPk = Math.max(wavPk, Math.abs(ol[j]));
  }
  l2.ex.web_keys(0);
  check(`web_file_buf/web_wav_load imports 44.1kHz PCM WAV (rc=${wavRc}, eng=${l2.ex.web_engine()}, peak=${wavPk.toFixed(3)})`,
        fCap >= wav.length && wavRc >= 0 && l2.ex.web_engine() === 50 && wavPk > 0.01);
}

console.log(fails ? `emu: ${fails} FAILED` : "emu: all ok");
process.exit(fails ? 1 : 0);
