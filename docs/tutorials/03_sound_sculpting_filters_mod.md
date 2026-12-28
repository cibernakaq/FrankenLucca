# Tutorial 03 — Sound Sculpting: ZDF Filters, Envelopes, LFOs & Super-Matrix

Prev: [02b — Synthesis Engines (Part 2)](02b_synthesis_engines_physical_vocal_drums.md) | [Manual Hub](../MANUAL.md) | Next: [04 — Effects Chain](04_effects_audio_chain.md)

Every track in **FrankenLucca Unleashed** shares a unified modulation architecture ordered strictly along the audio path (**Signal → Filter → Envelopes → LFOs → Super-Matrix**), paired with **`PARAM 8` live modulation rings**, **`TAKEOVER JOIN/JUMP`**, **`MANUAL` panel sync**, and 1-tap **`Compare A/B` / `RST` reset** (`ED_CRV ops 112–118`).

![EDIT FILTER Live Bode Curve](../images/fw_edit_filter.png)

---

## 1. Filters, `VOICE ALLOC`, `VOICE SPREAD` & Audio-Rate Waveshaping

### Primary Engine Filter (`EDIT > FILTER`), `VA PRO+` (`PG 1..4`) & Universal Twin Filter (`TWIN FLT`)
- **Live Interactive Bode Curve (`EDIT > FILTER`):** Engines with dedicated filters (`VA PRO` with **8 WDF/TPT models incl. `ST-MRPH`**, `ANALOG`, `P5 REV4`, `P600`, `RODEO`, `MARE`, `JUNO`, `BS-MONO`, `VITALIS`, `SEEDS`, `SURGE`, `DWAVE`, `GRNSM`) plot a live F1 + Twin F2 Bode magnitude curve (`LP` / `BP` / `HP`).
- **`#56 VA PRO` Nonlinear Circuit & Tri-VCO Stage (`EDIT > VA PRO+`, `PG 1..4`):**
  ![VA PRO+ PG 1..4 WDF Bode & Transfer Curves](../images/vapro_pro_480.png)
  Renders live WDF Bode magnitude + nonlinear saturation transfer curves alongside an active WDF topology diagram (`VCO -> 4xTH/DIOD/TPT-M -> RK2/ZDF/MRPH`), `3VCO` mix/X-Mod bars, and **4 touch/encoder sub-pages (`PG 1..4`)**:
  - **`1:WDF`:** `MODEL` (`WDF-LAD`..`ST-MRPH`), `WDFDRV` (stage saturation), `BIAS` / `MORPH` (asymmetric bias or `ST-MRPH` `LP->BP->HP->NOTCH`), and `DRIFT` (analog thermal drift).
  - **`2:FLT`:** `MODEL`, `BASS` (resonance bass compensation), `SLOPE` (`OB-OTA` / `ST-MRPH` pole/slope morph), and `DRIFT`.
  - **`3:VCO3`:** `V3 ST` (`-24..+24` st or `LK` when sub-locked), `V3 SHP` (`TRI -> SAW -> PLS`), `V3 LVL`, and `V3 DTN`.
  - **`4:TRIO`:** `V2 SHP` (`LINK` or independent `0..127`), `NOISE` (independent Pink/White level), `X-MOD` (`OFF` / `FM` `<64` / `RM` `>64`), and `V3 MOD` (`FREE`, `SUB-1`, `SUB-2`).
- **Universal Twin Filter (`EDIT > TWIN FLT` & `TWIN 2/2`):** Available **on all 73 selectable engines** with **19 modes**:
  - `OFF`, `LP`, `BP`, `HP`, `NOTCH`, `LADDR` (4-pole Moog), `COMB`, `OBX12`, `OBX24` (Oberheim ZDF), `K35` (MS-20 Sallen-Key), `DIODE`, `ZPLAN`, `COMBB`, `CWARP`, `RWARP`, `TRIPL`, `VOWEL`, `V.LPG`, and 8-pole 48 dB/oct **`8P-48`**.
  - Choose **`SERI`** or **`PARA`** routing and toggle **`LINK ON`** to track primary cutoff moves proportionally.

### `VOICE ALLOC`, `VOICE SPREAD`, `VOICE PRO` & `AUDIO FM`
- **`VOICE ALLOC` (`STEAL` vs `ACTIVE`):** Switch between 23 ms soft voice steal (`STEAL`) with per-voice DC clamping and **`ACTIVE`** voice allocation in `Sound Lab` / `MENU > CONTROL`.
- **`VOICE SPREAD` (`0..100%`):** Pan polyphonic voices progressively across the stereo field for instant widescreen width.
- **`EDIT > VOICE PRO`:** Select **16 Stereo Panner Maps** (`OFF`, `ALT`, `ROT4`, `ROT8`, `SIDES`, `SWARM`, `WIDE2`, `OCTLR`, etc.), **`VoiceMod`** (`ANLG`, `SPRD`, `HARM`, `CUST`), instant DCA **`SNAP`**, and Sostenuto (`CC 66`).
- **`EDIT > AUDIO FM`:** Modulate Twin Filter cutoff at **44.1 kHz** (`OSC`, `SUB`, `TIDES`, `NOISE`, `±48` st) and choose **6 ADAA waveshapers** (`FOLD`, `ASYM`, `SIN`, `WEST`, `CHEB`, `SOFT`, hold `GLO + K3`).

---

## 2. Envelopes in Signal-Flow Order (`ENV`)

![ENV Shaded Envelope](../images/fw_env.png)

Tap **`ENV`** to step cleanly through all envelope generators:
1. **`ENV` & `ENV DEST`:** Main Amp/Mod ADSR with shaded polygonal / 3D relief plot, plus direct `PITCH`, `CUTOFF`, `SHAPE`, and tempo-synced `ESYNC` targets.
2. **`ENV 2` & `CYCLE` / `CYCLE 2`:** Secondary ADSR modulator (`MS_ENV2`) plus loopable `RISE`/`FALL` cyclic envelopes (`LOOP` / `ONCE`, quadratic `CURVE`).
3. **`MSEG` & `TIDES 2`:** Touch-editable **8-node multi-segment envelope** (`OFF` / `ONE` / `LOOP` / `PING`) and Mutable Instruments slope generator (`AD`, `AR`, `LOOP`, **`AUDI`** `1V/oct` `20 Hz..10 kHz`).
4. **`#55 HYPER8` Per-Op `DAHDSR`:** Per-operator `Delay` (`0..2s`), peak `Hold` (`0..2s`), `STAGE`/`FULL` loop, and `1..15` amplitude `Quantize`.

---

## 3. LFOs (`PERLIN`, `LFO DELAY`, `LFO TRIG`), `SHAPER` & `SMAT 40`

![LFO 3D Lissajous & Routing](../images/fw_lfo.png)

1. **Dual LFOs + `PERLIN` + `LFO DELAY TIME` + `LFO TRIG`:**
   - Both `LFO` and `LFO 2` include classic waveforms, **`CHAO`** (non-repeating chaotic), **`SHAP`** (custom), and **`PERLIN`** (continuous smooth gradient noise for organic analog drift).
   - Dial **`LFO DELAY TIME`** so vibrato or filter motion blooms gently after note-on, or hold **`LFO`** anytime for momentary **`LFO TRIG`**.
2. **`SHAPER` & `LFO STEP`:** Draw custom **16-node curves** (`RAMP`, `STEP`, `SMTH`), or run a clocked 64-step **`LFO STEP`** (`SEMI` `-24..+24` st lock + `0..360°` per-voice `STAGGR`).
3. **`KOMPLEX`, `MOD 40` (`SMAT 40`), `CORDS` & `NOTE LOCK`:**
   - **40 per-track Super-Matrix slots (`MOD 40`):** Mix `57+` sources (`POLY AT`, `CC74`, `MAC 1..8`, `PAD X/Y/Z`, `ENVF`, `ALT`, `TIDE`, `SWARM`) with `LIN`/`EXP`/`LOG`/`S-CRV`/`STEP` curves, `BI`/`UNI`/`ABS`/`GATE` polarity, and `ADD`/`VCA` slot cross-modulation (bulk `op 115`).
   - **`KOMPLEX`, `CORDS` & `NOTE LOCK`:** Add 4D chaotic morphing (`KOMPLEX`), `16` Sprott `TIDE`/`SWARM` cables, and per-pitch-class parameter locks.

---

## 4. `PARAM 8` Rings, `TAKEOVER JOIN`, `MANUAL`, `WAYPNTS` & `MICRO 61`

![SAVE WAYPNTS 4-Corner Bilinear Morph](../images/fw_save_waypoints.png)

- **`PARAM 8` Live Modulation Rings (`op 118`):** Each of the 8 under-LCD knobs displays a live outer **modulation ring** tracking active LFO/Envelope/Matrix deltas in real time.
- **`TAKEOVER JOIN` & `MANUAL`:** With **`TAKEOVER = JOIN`**, turning a knob shows catch-direction arrows until it meets the stored parameter value (preventing sudden jumps). Tap **`MANUAL`** in `Sound Lab` to snapshot all live physical knob positions onto the active track.
- **Macros, `WAYPNTS`, `TAPE MOT`, `XYZ PAD` & `MICRO 61`:** Sculpt with 8 **`MACROS`** (`CC 56..63`), morph 4 corners + `FAVS 1-8` on **`WAYPNTS`**, record 4 knob lanes on **`TAPE MOT`**, perform on **`XYZ PAD`** (`CC 85..88`), toggle **`Compare A/B`** (`op 114`), or load up to `16` Scala `.scl` / `.kbm` tunings in **`SCL > MICRO 61`**.

> **Try this right now:** Assign `LFO 1` (`PERLIN`) to Twin Filter `CUT` in `LFO DEST`, raise `LFO DELAY TIME` to `35%`, and watch the **`PARAM 8`** modulation ring breathe smoothly around your `CUT` knob!

---

Prev: [02b — Synthesis Engines (Part 2)](02b_synthesis_engines_physical_vocal_drums.md) | [Manual Hub](../MANUAL.md) | Next: [04 — Effects Chain](04_effects_audio_chain.md)
