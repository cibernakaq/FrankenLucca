# FrankenLucca Unleashed — Engine Specification Guide (64 Active Engines Across 8 Families)

FrankenLucca Unleashed v5.25 organizes **64 active synthesis engines** across **8 Flagship-First families** (`NENGINES = 88`). Legacy engine IDs remain intact internally (`core.h`): all **23 retired redundant engines** redirect automatically to their consolidated parents via `ul_engine_resolve_alias()` so existing `.f11`/`.f12` projects, `.ulp2`/`.u3p` presets, user slots, and SysEx scripts continue to load without breakage.

> [!NOTE]
> **v5.24 Engine Upgrades & Architecture:**
> - **Retired in v5.24 (`72 -> 63`):** `3 LOFI -> 23 SID`, `31 TONE -> 55 HYPER8`, `41 SVF-ANALOG -> 56 VA PRO`, `42 BASS-DRIVE -> 59 BS-MONO`, `44 RODEO -> 56 VA PRO`, `46 FMX -> 55 HYPER8`, `47 -> 53 SURGE`, `67 -> 84 RAVE-AI`.
> - **Un-retired in v5.25 (`63 -> 64`):** `#54 TTS-VOX` (hybrid bilingual ES/EN C11 formant/FOF + offline Chotu-TTS EN / Piper-MeloTTS ES neural WAV slot).
> - **Unified `float32` Audio Bus & `DUAL ENG` v2:** Stereo `float32` voice rendering + ADAA1/ADAA2 double-precision antialiasing + 14-engine Tier-D compatibility matrix (`ul_dual_eng_compat`).
> - **New v5.24 Highlights:** `PHYS 2` v3 (true `2*pi` modal bells, Charango double-course/rasgueo, re-voiced Arpa Andina, Electric Guitars, Yaybahar), `TAPE-TRON` (fixed rewind, capstan sag, head bump, azimuth, dropouts), `ATTRACTOR` (free chaotic orbits + slow X/Y/Z drift), `BYTEBEAT` (live RT-safe RPN bytecode compiler/VM `USER EXP`), `VOX PRO v3` (diphonic Khoomei/Sygyt/Kargyraa + microtonal choir + diphthongs), `FM6 -> DX1` (Poly-AT + stereo Dual-Side spread), `WSEQ v2` (4 polyrhythmic lanes + stereo pan), `VOCODER` (>4 kHz sibilant bypass + quick internal carrier), `ARP v2` (`LSYS`, `CA1D`, `MARKOV2`, `NEUCLD`), and new inserts **`INHARM`** (`51`) & **`P12`** (`52`).
> - **Dual Offline TTS (Studio host, zero RT ONNX):** **Chotu-TTS** (EN) + **Piper / MeloTTS** (ES) synthesizing playable 16-bit PCM buffers offline into `VOCODER` / `SAMPLE`.
> - **Honest Ceiling Note:** Classic fixed-point engines (`RINGS`, `BRAIDS`, `PLAITS`, `SID`, `CZ`, `SAMPLE`, `SLICE`, `DRUM`, `DRUM-X`, `HEX`) intentionally retain fixed-point arithmetic to preserve their authentic character, while physical/modal/spectral/analog flagships (`PHYS 2`, `MARE`, `VOX PRO v3`, `TAPE-TRON`, `ATTRACTOR`, `BYTEBEAT`, `SURGE`, `VITALIS`, `HYPER8`, `CHEBYSHEV`, `PLATE-2D`, `COLLIDE-NL`, `SWARM-3D`, `WAVELET`) run cleanly in `float32` with double-precision ADAA.

---

## Family 1: Flagship Hybrid & Wavetable (`11` Engines)

| ID | Name | Synthesis Technology | Sonic Strengths | Best Instruments & Roles |
|---|---|---|---|---|
| 53 | **SURGE** | Multi-algo Classic/Modern/Window/Alias/FM3/Wavetable + Surge XT `.wt`/`.u1p` | Huge dynamic range, crisp anti-aliased highs, deep modulation | Modern leads, stacked basses, cinematic pads, hybrid plucks |
| 61 | **VITALIS** | 16-voice 256-pt Real IFFT spectral-morphing & dual-warp wavetable | Surgical harmonic sculpting, vocal formants, phase smear | Evolving wavetable pads, neuro basses, formant leads, bells |
| 29 | **WAVE** | Procedural + 64-slot Wavetable synth (`WAVE+` WaveDraw/SpecDraw, folds) | Raw digital-to-analog wavetable sweep with clean wavefolding | PPG-style choirs, metallic sweeps, chiptune-hybrid keys |
| 55 | **HYPER8** | 8-operator PM/FM/PD/Sync kernel matrix + `K-FOLD` / `K-HYPR` waveshaping | Massive harmonic density, glassy transients, aggressive FM | Concert EPs, metallic percussion, complex neuro basses, bells |
| 57 | **SEEDS** | 4-seed `A->B->C->D` waypoint morph (`ADD`/`RM`/`FM`/`HYBRD` + dust) | Organic continuous cross-timbral morphing | Soundscapes, evolving pads, expressive performance leads |
| 70 | **SPECTRA** | 24-partial sinusoidal + 4-band ZDF stochastic residual + onset transient (SMS) & additive tilt | Acoustic realism meets surreal harmonic stretching | Acoustic/hybrid flutes, cello, brass flares, glass bells, organs |
| 17 | **WSEQ** | Step-morphing wave sequencer with crossfade | Rhythmic timbral motion synchronized to tempo or envelope | Pulsing pads, rhythmic arps, vector-like moving textures |
| 22 | **VECTOR** | 4-corner XY vector oscillator morphing with auto-orbit | Seamless timbral blending between four wave sources | Motion pads, glassy atmospheres, expressive XY keys |
| 15 | **VPS** | Dual-inflection Vector Phase Shaping | Expressive formant & vowel-like harmonic sweeps from pure waves | Vocal synth leads, nasal basses, hollow bells |
| 21 | **TERRAIN** | 2D orbital Wave Terrain trajectory synthesis | Smooth yet unpredictable timbral modulation via orbit radius/angle | Liquid leads, alien pads, harmonic textures |
| 68 | **MOSAIC v2** | Multi-grain micro-wavetable mosaic synthesizer (`32` presets) | Shimmering granular-wavetable clouds and rhythmic scatter | Ambient pads, crystalline plucks, textured beds |

---

## Family 2: Virtual Analog & Classics (`14` Engines)

| ID | Name | Synthesis Technology | Sonic Strengths | Best Instruments & Roles |
|---|---|---|---|---|
| 32 | **P5** | Dual VCO + 2x OS SSI (Rev1/2) & Curtis (Rev3/4) VCF + Poly-Mod + VINTAGE drift | Authentic classic 5-voice warmth, hard sync, self-oscillation | Classic brass, sync leads, poly keys, warm pads, funk bass |
| 48 | **POLY-600** | Dual VCO + resonant VCF + Poly-Mod + `16 / 6 / 8`-voice polyphony | Punchy 80s dual-VCO polyphony with subtle voice-to-voice character | Poly brass, arps, synth keys, stacked unison chords |
| 26 | **J-106** | DCO saw/pulse + sub-oscillator + Dual-BBD stereo chorus + HPF | Instant mix-ready sweet spots, lush stereo width | Warm pads, synthwave bass, classic strings, stabs |
| 18 | **CS-POLY** | Dual-layer VCO + serial HP/LP resonant filters + ring mod | Expressive swelling brass/strings, sweeping filter expression | Vangelis-style brass, soaring leads, expressive pads |
| 56 | **VA PRO** | Dual/Tri-VCO PolyBLEP + 7 WDF/ZDF filter models (`LAD`, `DIODE`, `K35`, `OBOTA`, `LP12`, `COMB`, `FORMNT`) | Deep analog circuit saturation, supersaw/trio stacks, screaming filters | Supersaw trance leads, Moog/MS-20 bass, acid squelches |
| 41 | **SVF-ANALOG** | Dual-oscillator + 12 dB state-variable morphing LP/BP/HP/Notch VCF | Creamy open midrange, silky resonance | Poly brass, airy pads, expressive funk plucks |
| 42 | **BASS-DRIVE** | Sub-harmonic dual-sub oscillator + resonant bass VCF + overdrive | Massive low-end weight and saturated midrange punch | Sub basses, acid lines, aggressive mono leads |
| 59 | **BS-MONO** | Dual PolyBLEP DCO + `K-WASUB` sub + filter FM + 12/24 dB OTA/Diode + LFO Grid (incl. poly presets) | Tight sub-weight, classic 303 diode squelch, tempo wobbles | Acid 303 basslines, Reese/Neuro bass, 808 subs, wobbles |
| 44 | **RODEO** | Dual-VCO OB-style polysynth with voice-pan spread & analog drift | Wide brassy analog chords with natural detune bloom | Arena poly brass, warm detuned pads, rock synths |
| 45 | **MARE** | 4-VCO paraphonic/polyphonic dual-ladder dark analog synth | Massive 4-oscillator chordal/round bass density | Paraphonic leads, dark analog pads, fat multi-VCO bass |
| 0 | **ANALOG** | Efficient 2x VA oscillator + sub/PWM + 6-mode VCF (48 curated OSS presets) | Lightweight, punchy, low-CPU bread-and-butter analog | Basslines, rave leads, PWM strings, retro arps |
| 16 | **STRINGS** | Divide-down 16'/8'/4' oscillator bank + lush multi-tap BBD ensemble | Instant 1970s/80s string-machine shimmer and choir wash | Solina/ensemble strings, space choirs, analog string stabs |
| 23 | **SID** | 3-oscillator C64 6581/8580 wave emulation + ring mod + sync + multi-mode VCF | Gritty chiptune arps, 8-bit ring bells, raw PWM bass | Chiptune leads, fast arpeggios, retro game SFX |
| 3 | **LOFI** | Aliased 8-bit wavetables with sample-rate crunch | Crunchy vintage digital bite | 8-bit leads, lo-fi chord stabs, retro bass |

---

## Family 3: FM, Phase & Chaos (`7` Engines)

| ID | Name | Synthesis Technology | Sonic Strengths | Best Instruments & Roles |
|---|---|---|---|---|
| 46 | **FMX** | 6-op multi-waveform PM/FM/Ring synthesizer | Bright harmonic bells, tight FM basses, hybrid EP tones | Electric pianos, modern FM basses, glassy leads |
| 12 | **FM6** | 6-op 32-algorithm DX7-compatible FM synthesis + `.syx` bank import | Classic 1980s digital precision and percussive attack | Tine EPs, tubular bells, slap basses, marimbas, organs |
| 31 | **TONE** | uPD933-style phase & ring modulation synthesis | Crispy, biting early-digital phase/ring spectra | Metallic keys, sharp digital basses, resonant synth brass |
| 27 | **CZ** | Double-DCW Casio-style phase distortion + ring/noise modulation | Warm-to-nasal PD sweeps without resonant filter loss | PD brass, hollow organs, glass bells, resonant sweeps |
| 69 | **ATTRACTOR** | Chaotic dynamical oscillator (Lorenz/Rossler) + harmonic folding | Organic non-repeating pitch/timbre drift and grit | Experimental leads, evolving drones, chaotic textures |
| 71 | **TZFM-LPG** | Clean-room West Coast Through-Zero PM + Bessel Wavefolder + Vactrol Low-Pass Gate (`24` presets) | Elastic zero-crossing FM symmetry & natural woody vactrol ring-out | West Coast bongo/plucks, metallic bells, rubbery TZFM basses |
| 77 | **CHEBYSHEV** | Wave 6 Le Brun Chebyshev $T_n(x)$ polynomial harmonic shaper up to order 12 (`24` presets) | Exact bandlimited partial weights and odd/even waveshaping morphs | Additive brass, glass organs, harmonic leads, elastic basses |

---

## Family 4: Physical Modeling, Keys & Organs (`11` Engines)

| ID | Name | Synthesis Technology | Sonic Strengths | Best Instruments & Roles |
|---|---|---|---|---|
| 58 | **FRODHES** | Modal tine/reed/bar physical EP & mallet model + pickup bark + tremolo | Authentic dynamic bell-to-bark velocity response | Rhodes MK1/Dyno, Wurlitzer, vibraphone, marimba |
| 7 | **TONEWHEEL** | 9-drawbar tonewheel B3 + anti-click contact envelope + Scanner C/V + dual-rotor Leslie | Smooth jazz/gospel/rock organ with authentic rotary swirl | Jazz 888, gospel swells, prog rock overdrive organ |
| 51 | **PHYS 2** | Coupled acoustic waveguide + modal resonator + body dispersion | Natural acoustic resonance, wood/air/string coupling | Plucked strings, wooden flutes, ocarinas, tuned percussion |
| 37 | **RINGS** | 6-mode modal, sympathetic string, & FM physical resonator (MIT) | Lush shimmering acoustic & sympathetic decays | Plucked harps, singing bowls, sympathetic bells, ambient strums |
| 36 | **ELEM** | Bow/blow/strike exciter feeding modal resonator + Ominous Voice (MIT) | Continuous physical articulation from bow to air to strike | Bowed glass, blown pipes, struck metallic plates |
| 38 | **BRAIDS** | 48-shape macro oscillator covering VA, FM, physical, vocal & wavefold (MIT) | Instant access to classic modular oscillator archetypes | Plucks, chord stabs, FM bells, vowel tones, chiptune |
| 66 | **SCANNED** | 2D spring-mass scanned synthesis mesh | Slow organic morphing spectra with tactile hammer attacks | Evolving hybrid keys, woody basses, bowed drones |
| 65 | **PULSAR** | Pulsar & Formant-Wave-Function (FOF) train synthesis | Elastic formant bursts, vocal-electronic hybrid timbres | Talking leads, pulsar textures, resonant bells |
| 72 | **WIND-BOW** | Clean-room coupled conical/cylindrical bore jet-flute, single-reed & Helmholtz bowed string (`40` presets, incl. Andean Quena/Siku/Tarka) | Expression-responsive acoustic embouchure, overblow harmonics & bow slip-stick bite | Shakuhachi, Quena, Duduk, Ney, Cello, Erhu, Bowed Vibraphone |
| 74 | **BRASS-LIP** | Wave 6 bidirectional lip-reed pressure ODE + flaring bell waveguide (`34` presets) | Dynamic embouchure pedal rumble to bright trumpet/horn flare | French horn, trumpet, trombone, mute brass, didgeridoo |
| 82 | **PLATE-2D** | Wave 7 bilinear 2D FDTD Kirchhoff plate resonator (`44` presets incl. Pre-Columbian & `WOODBX`/`RATTLE` Afro-Peruvian) | Rich inharmonic cymbal, gong, cajon & mallet membrane propagation | Tam-tam gongs, metallic bowls, cajon/quijada, cinema impacts |
| 86 | **COLLIDE-NL** | Nonlinear 2D multi-body collision physical modeler + `ul_trk_sc_ring` sidechain exciter (`32` presets) | Dynamic impact bounce, tectonic crackles & live audio excitation | Metallic gamelan, cracking ice, prepared strings, cosmic collisions |

---

## Family 5: Granular, Sampler & Vocoder (`10` Engines)

| ID | Name | Synthesis Technology | Sonic Strengths | Best Instruments & Roles |
|---|---|---|---|---|
| 50 | **GRNSM** | 8-mode polyphonic granular, WSOLA time-stretch, freeze, splat & `LIVEIN` + `SFZ1` | Versatile sample mangling, infinite harmonic freeze, live input capture | Granular pads, time-stretched choirs, glitch hits, SFZ playback |
| 39 | **BEADS** | Wavetable granular cloud processor with seed, density & pitch spray (MIT) | Musical granular clouds synchronized to wavetable banks | Shimmering ambient beds, crystalline swells, textured keys |
| 4 | **SAMPLE** | PCM / ADPCM multi-zone sampler + `.sf2` SoundFont auto-loader + bit/sample crush | Realistic acoustic instruments plus crunchy 12-bit/lo-fi character | Grand piano, acoustic bass, brass sections, lo-fi vinyl keys |
| 13 | **SLICE** | 16-slice transient loop chopper (`AUTO`/`MAN`/`REV`/`LOOP`) | Tight tempo-locked breakbeat chopping and rhythmic stutters | Drum break chops, piano riff slices, user loop mangling |
| 60 | **GRIMM** | Dark ambient oscillator + 3-band ghost formants + tape dust + 4-line Hadamard FDN | Deep cavernous atmosphere right out of the voice | Dungeon synth pads, dark choirs, lo-fi tape drones |
| 52 | **VOX PRO** | 5-formant FOF vocal synthesizer across 7 calibrated vocal tracts | Expressive choir swells, throat singing, talkbox & formant basses | Cathedral choirs, solo vocal leads, talkbox, monster/alien FX |
| 54 | **TTS-VOX** | Hybrid bilingual ES/EN C11 G2P formant/FOF synthesizer + offline Chotu-TTS EN / Piper-MeloTTS ES WAV playback | Programmable sung phrases, spoken melodies & neural voice samples | Sung choir hooks, vocoder-like vocal phrasing, offline TTS playback |
| 19 | **DRONE** | Self-sustaining harmonic drone & CELL ambient engine | Continuous hands-free harmonic beds and subtle motion | Ambient drones, meditative beds, textural layers |
| 47 | **HYBRID** | 3-oscillator wavetable + dual filter + 16-slot matrix + 4 macros | Deep self-contained hybrid modulation architecture | Complex evolving leads, layered hybrid pads, cinematic keys |
| 79 | **LPC-BEND** | Wave 6 Linear Predictive Coding formant filter bank + bent excitation (`30` presets) | Crisp vocal tract articulation with glitch, whisper & pitch-warped formants | Talkboxes, vintage speech synths, whispered choirs, warped electro basses |
| 85 | **TAPE-TRON** | Virtual analog dual-bank tape loop sampler w/ capstan wow, flutter & `TAPE MOT` (`32` presets) | Classic orchestral tape warmth, pitch sag & mechanical transport stop | Vintage tape strings/flutes/choirs, ambient loops, lo-fi score keys |

---

## Family 6: Bio-Acoustic, Organic & Percussion (`6` Engines)

| ID | Name | Synthesis Technology | Sonic Strengths | Best Instruments & Roles |
|---|---|---|---|---|
| 62 | **FAUNA v2** | Dynamical avian syrinx ODEs (`Hopf`/`Bogdanov-Takens`), `47` species, insect wing-clap & poultry bioacoustics (`86` presets) | Zero-sample living nature voices (roosters, macaws, bees/wasps, wolves, whales, sirens, cosmic beasts) | Organic foley layers, expressive animal/mythical leads, ambient soundscapes |
| 73 | **TEXTURA** | Clean-room procedural multi-layer nature & environmental acoustic biome synth (`44` presets) | Lush evolving zero-sample soundscapes across weather, forests, ocean & hearths | Rainstorms, surf, alpine wind, tropical dusk, volcanic vents, cinematic foley |
| 64 | **NOISE PRO** | 8-algo procedural noise (`VELVET`, `PERLIN`, `WDFNZ`, `RESO3`, `SHPRD`, `CRACKL`, `BITGLCH`, `DUST3D`) (`64` presets) | Rich non-fatiguing noise, vinyl crackle, Shepard risers, 3D sparks & weather textures | Wind/rain textures, lo-fi crackle, risers, synthesized hats/snares |
| 34 | **DRUM-X** | Extended 8-lane synthesized analog/FM drum machine | Crisp electronic kicks, snares, hats & pitched FM percussion | Techno/electro kits, punchy layered percussion |
| 40 | **HEX** | 6-voice multi-algo digital/FM/Karplus drum DSP | Snappy transient punch and metallic industrial percussion | Industrial drums, FM percussion, IDM kits |
| 10 | **DRUM** | Classic 8-lane hybrid synth + sample drum kit | Immediate mix-ready acoustic & electronic kits | Hip-hop, house, breakbeat & rock percussion tracks |

---

## Family 7: Modular, AI & User WASM (`4` Engines)

| ID | Name | Synthesis Technology | Sonic Strengths | Best Instruments & Roles |
|---|---|---|---|---|
| 35 | **PLAITS** | Full 24-model official macro synth (incl. DX7, speech, chords, modal, swarm) (MIT) | Instant bread-and-butter modular palette across 24 algorithms | Chords, FM percussion, wavefold leads, speech, bass |
| 67 | **NEURAL** | Neural-inspired DDSP harmonic+noise morph synthesizer (Hexagon NPU / CPU) | Smooth learned-timbre harmonic morphing | Hybrid acoustic-electronic leads, expressive pads |
| 84 | **RAVE-AI v2** | Neural Audio Variational Timbre Space + `ul_trk_sc_ring` live sidechain timbre transfer & LiteRT latent injection (`32` presets) | Smooth real-time neural timbre morphing steered by NPU/CPU LiteRT `.tflite` or live track audio | Expressive AI-steered leads, glass choirs, hybrid cellos & evolving beds |
| 63 | **USER DSP** | 8 built-in topologies + `wasm3` sandboxed custom `.wasm` (Faust / Plugdata `hvcc` / C) | User-authored synthesis modules without reflashing firmware | Custom community synths, Faust instruments, Pure Data patches |

---

## Family 8: Spectral & Experimental (`6` Engines)

| ID | Name | Synthesis Technology | Sonic Strengths | Best Instruments & Roles |
|---|---|---|---|---|
| 75 | **SUBHARM** | Wave 6 Mixtur-Trautonium & Subharmonicon 4-subharmonic Polyrhythmic Undertone engine (`24` presets) | Rich sub-octave choral stacks and stepped undertone polyrhythms | West/Berlin-School sub-basses, subharmonic chords, cinematic brass |
| 76 | **GENDYN** | Wave 6 Xenakis Dynamic Stochastic Synthesis (`24` presets) | Evolving non-periodic stochastic timber with barrier reflection | Avant-garde leads, Brownian textures, metallic/bowed morphs |
| 78 | **GLISSON** | Wave 6 Curtis Roads microsound glisson grain clouds (`24` presets) | Shimmering frequency-swept micro-grains & stochastic scatter | Microsound clouds, sci-fi choirs, granular risers & bells |
| 80 | **BYTEBEAT** | Wave 6 integer bitwise algorithmic micro-synth (`24` presets) | Crunchy Sierpinski harmonics, bit-shift basslines & chip glitches | Algorithmic electro, chiptune percussion, glitch FX |
| 81 | **PHASE-VOC v2** | 128-pt real FFT analysis-resynthesis Phase Vocoder w/ `ul_trk_sc_ring` live structural cross-morphing & Note 2+ clarity (`33` presets) | Spectral freeze, live carrier/modulator morph & formant-shifted resonance | Frozen spectral pads, crystal atmospheres, cross-morphed keys |
| 83 | **WAVELET** | Wave 7 6-level Haar & Daubechies-4 discrete wavelet packet synthesizer (`26` presets) | Localized time-frequency scaling transients & transient-harmonic separation | Plucked transient sparkles, wavelet organs, glitch textures |
| 87 | **SWARM-3D** | Binaural HRTF spherical spatial swarm w/ Doppler, air absorption & movable virtual mics (`40` presets) | Physical enveloping 3D orbit width & deep binaural movement | Orbiting strings, massive cosmic entities, spatial ambient clouds |

---

## Retired ID Alias Table (`15` Legacy IDs -> Consolidated Parents)

| Legacy ID | Legacy Name | Consolidated Target | Preset / Mode Folding |
|---|---|---|---|
| `2` | `PHASE` | `27` **CZ** | `PD BRASS`, `PD ORGAN`, `PD RESO`, `PD WIRE` folded into `CZ` |
| `5` | `VOICE` | `52` **VOX PRO** | `CHOIR AAH`, `CHOIR OOH`, `VOX HUMNA`, `WOW BASS`, `TALKBOX` folded into `VOX PRO` |
| `6` | `TRIO` | `56` **VA PRO** | `TRIO BASS`, `ARP LEAD`, `RING BELL` folded into `VA PRO` Tri-VCO bank |
| `8` | `GRAIN` | `50` **GRNSM** | `GR GLITCH`, `DUST CLD`, `HALO SHIM` folded into `GRNSM` |
| `9` | `PHYS` | `51` **PHYS 2** | Waveguide/modal models covered directly by `PHYS 2` |
| `11` | `NOISE` | `64` **NOISE PRO** | `WIND ANLG`, `RAIN DUST`, `ARCADE 7B`, `META NOIZ` folded into `NOISE PRO` |
| `14` | `ADPCM` | `4` **SAMPLE** | `BITS` bit-crushing + `12BIT BRAS`/`LOFI VINYL` cover retro grit in `SAMPLE` |
| `20` | `SUPER` | `56` **VA PRO** | `SUPER LEAD`, `SUPER PAD`, `HOOVER SAW` folded into `VA PRO` |
| `24` | `PROPHET` | `32` **P5** | `P5 BRASS CL`, `P5 SYNC SWP`, `P5 PMOD BEL`, `P5 WAH SWP`, `UL OBXPRF`, `UL TIDES P` folded into `P5` |
| `25` | `PL:LIT` | `35` **PLAITS** | Full 24-model `PLAITS` supersedes the 4-model Lite variant |
| `28` | `ACID` | `59` **BS-MONO** | `ACID LINE`, `ACID SQR`, `ACID RAGE`, `ACID DUB` + poly modes (`BS2 POLY`, `ACID POLY`) folded into `BS-MONO` |
| `30` | `STRETCH` | `50` **GRNSM** | `GLACIER`, `FROZEN ST`, `FOG WASH` folded into `GRNSM` WSOLA/Freeze modes |
| `33` | `ADDTV` | `70` **SPECTRA** | `DRAW ORGAN`, `PLUCK HARP`, `SOLAR PAD`, `INHARMONC`, `METAL CLNG`, `QUANTUM PD` folded into `SPECTRA` |
| `43` | `ENSEMB` | `16` **STRINGS** | `VINTAGE ENS`, `GLASS CHOIR`, `DUSK ORCH`, `ABYSS PAD`, `BREATH CHIR`, `HUGE ENSEMB` folded into `STRINGS` |
| `49` | `DWAVE` | `29` **WAVE** | Merged into `WAVE` (`WAVE+` wavetable synthesizer) |
