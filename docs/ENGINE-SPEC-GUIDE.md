# FrankenLucca Unleashed — Complete 73-Engine Specification & Sound-Design Guide (`v5.54`)

> **Academic Literature & Technical Critiques:** See [`docs/ENGINE_ACADEMIC_REFERENCES.md`](ENGINE_ACADEMIC_REFERENCES.md) for verified peer-reviewed citations across all 73 engines.

This reference maps **1:1** to `ENGINE_ORDER[73]` in [`firmware/src/engines.c`](../firmware/src/engines.c) and [`data_pack/factory_catalog.json`](../data_pack/factory_catalog.json) (**73 active selectable engines**, **97 total internal slots** including 23 retired aliases + reserved `#1 DIGITAL`, **3,473 audited ALL-CAPS EN factory presets** + **641 Surge XT Base** presets = **4,114 in-app**, **61 active insert FX (`62` enum slots incl. `IT_OFF`, `UPOLS` NEON `IT_CONVL` w/ `USR1..USR4` `.wav` IRs)** featuring `#58 SPFRZ`, `#59 IT_HTUNE`, `#60 IT_DISPR` & `#61 IT_DYNEQ`, **`WaveScan` Q8 (`#55 HYPER8` / `#61 VITALIS`)**, **`ADDITIVE-512` NEON (`#90`)**, **`#7 TONEWHEEL` 9 drawbars**, **`#75 SUBHARM` 4 dividers**, **77 built-in microtonal scales** + 72-deg Scala `.scl`/`.kbm`, **Hip-Hop Beatmaking & Live MC Suite**, **`#86 COLLIDE-NL` `STK-SLP`**, and **420 Showcase FX rigs**).

> **Precision & Portability Note:** All core engines run in portable C11/C++17 with zero Android/JNI/Windows headers inside `firmware/src/`. Modern and flagship engines use native `float32` stereo rendering (`ENG_RENDER_F32`) with ARM64 NEON / x86 SSE2 acceleration via `fl_simd.h`; legacy integer-optimal engines (such as `#23 SID` and `#80 BYTEBEAT`) intentionally preserve exact integer semantics where it best serves their sonic authenticity.

---

## Family Summary (`ENGINE_ORDER[73]`)

| # | Family Name | Active Engines | Total Presets | Primary Domain |
|---|---|---|---|---|
| **F1** | Flagship Hybrid & Wavetable | **11** | 680 | Wavetables, spectral morphing, wave sequencing, multi-layer pads/leads |
| **F2** | Virtual Analog & Classics | **10** | 669 | Classic polysynths, WDF/RK2 analog monos/leads, rock/acid basses, SID |
| **F3** | FM, Phase, Waveshaping & Chaos | **5** | 234 | 6-op DX1/DX7 FM, PD/CZ, Chebyshev, TZFM+LPG, chaotic attractors |
| **F4** | Physical Modeling, Winds, Keys & Organs | **14** | 655 | Guitars (incl. Rock & 10 articulations), pianos, organs, winds, bells |
| **F5** | Granular, Sampler & Vocoder | **9** | 376 | Granular clouds, ROM/SF2 sampling, slicing, singing/lyric voice, drones |
| **F6** | Bio-Acoustic, Organic & Percussion | **6** | 273 | Bio-acoustic creatures, textures, noise, rock/electronic/IDM drum kits |
| **F7** | Modular, AI & User WASM | **4** | 182 | Plaits macro, Moog-inspired `MODULAR-X`, `RAVE-AI` NPU/DDSP, `USER DSP` |
| **F8** | Experimental, Spectral & Microsound | **14** | 404 | Subharmonics, GENDYN, wavelets, Wasserstein OT, Port-Hamiltonian, 2D PDE |
| **TOTAL** | **8 Flagship-First Families** | **73** | **3,473** | Complete hybrid workstation palette (rock, orchestral, electronic, experimental) |

*(Note: Individual family preset sums match exact `factory_catalog.json` counts per engine listed below.)*

---

## Family 1 — Flagship Hybrid & Wavetable (11 Engines)

| ID | Engine | Presets | Technology / Precision | Best Suited For | Honest Design Limits |
|---:|---|---:|---|---|---|
| 53 | **SURGE** | 124 | Hybrid dual-osc / wavetable + multi-mode filter (`float32` + NEON) | Aggressive EDM/synthwave leads, reese basses, big chords, modern scoring | High harmonic stacks need moderate headroom on dense chords |
| 61 | **VITALIS** | 99 | 256-pt IFFT spectral wavetable + dual warp + 8-slot **WaveScan** (`float32` + NEON) | Evolving cinematic pads, formant sweeps, modern bass design | Heavy spectral morphing draws more CPU than basic VA |
| 29 | **WAVE** | 73 | Classic PPG/Microwave-style wavetable + wave envelope (`float32`) | Vintage digital pads, glassy keys, brassy sweeps | Stepped antique flavor by design; use `VITALIS` for ultra-smooth IFFT |
| 55 | **HYPER8** | 91 | 8-layer supersaw / hyperswarm + 8-slot **WaveScan** morphing (`float32` + NEON) | Trance walls, wide stereo pads, festival unison stabs, evolving wavetable scans | Best for wide stacked textures rather than intimate dry solo instruments |
| 57 | **SEEDS** | 83 | Multi-seed generative wave-morphing synth (`float32`) | Ambient textures, organic evolving beds, arpeggiated sequences | Less suited for strict surgical acoustic imitation |
| 70 | **SPECTRA** | 30 | Harmonic partial additive/spectral bank (`float32`) | Shimmering bells, airy pads, crystalline chimes | Naturally breathy/airy upper partials — characteristic of additive spectra |
| 17 | **WSEQ** | 39 | Built-in wave sequencer / crossfading step waves (`float32`) | Rhythmic pulsing beds, evolving Berlin-School ostinatos | Fixed internal wave-step structure; pair with `SEQ` for note phrasing |
| 22 | **VECTOR** | 41 | 4-corner X/Y vector plane morph (`float32`) | Classic Prophet VS / Wavestation pads, XYZ touch sweeps | Static unless modulated by X/Y pad, LFO, or envelope |
| 15 | **VPS** | 32 | Vector Phase Shaping oscillator (`float32`) | Modern digital leads, glassy plucks, vocal-like formants | Narrower raw wave palette than full wavetable editors |
| 21 | **TERRAIN** | 35 | 2D wave-terrain orbit synthesis (`float32`) | Metallic timbres, organic motion, shifting leads | High orbit radii produce complex overtones quickly |
| 68 | **MOSAIC** | 32 | Multi-oscillator mosaic + 16-dim cosine embedding matcher (`float32` + NEON) | Complex hybrid pads, evolving film beds, semantic corpus stitching | Dense texture by design; lighter mixes benefit from gentle EQ |

## Family 2 — Virtual Analog & Classics (10 Engines)

| ID | Engine | Presets | Technology / Precision | Best Suited For | Honest Design Limits |
|---:|---|---:|---|---|---|
| 32 | **P5** | 57 | Prophet-5 Rev4 clean-room (`Saadet`, `float32`) | Classic analog brass, arena rock poly, sync leads, silk pads | 2-osc classic voice architecture; use `VA PRO` for 3-VCO Moog/JP-8 |
| 48 | **POLY-600** | 255 | Classic DCO/poly synth bank (`float32`) | Huge instant retro palette, pop chords, 80s basses/pads | Intentional vintage DCO character; subtle drift vs discrete VCO |
| 26 | **J-106** | 44 | Juno-106 style DCO + BBD chorus (`float32`) | Warm lush pads, synthwave arps, punchy sub-augmented basses | Single-oscillator simplicity — brilliance comes from chorus + filter |
| 18 | **CS-POLY** | 36 | CS-80 inspired dual-layer poly (`float32`) | Vangelis brass sweeps, expressive aftertouch leads, swells | Best when driven with velocity/aftertouch expression |
| 56 | **VA PRO** | 67 | 5-model WDF/RK2 nonlinear 3-VCO VA (`float32` + NEON) | Minimoog/Memorymoog/JP-8, arena rock leads, prog Moog solos | Higher CPU than basic `ANALOG` due to RK2/WDF ladder/OTA filters |
| 59 | **BS-MONO** | 42 | Acid/BS2 nonlinear monosynth + sub (`float32`) | Acid 303, neuro reese, Rock P-Bass/Fuzz/Prog Rick basses | Mono-focused voicing (optional poly mode exists for chords) |
| 45 | **MARE** | 43 | Expressive warm analog-hybrid polysynth (`float32`) | Neo-soul keys, warm chords, mellow pads | Warm/rounded ceiling by design; layer with `SURGE` for aggressive bite |
| 0 | **ANALOG** | 48 | Ultra-light classic dual-osc VA (fixed/`float32`) | Fast bread-and-butter basses, plucks, retro leads | Minimal CPU footprint; fewer nonlinearities than `VA PRO` |
| 16 | **STRINGS** | 41 | Classic ensemble string machine (`float32`) | Solina/70s analog strings, vintage orchestral pads | Synthetic ensemble character; use `WIND-BOW`/`PHYS 2` for solo bowed |
| 23 | **SID** | 26 | C64-style lo-fi chip synth (exact integer core) | Chiptune, gritty retro leads, sharp arpeggios, lo-fi bass | Deliberate 8-bit/chip aliasing & stepped modulation authenticity |

## Family 3 — FM, Phase, Waveshaping & Chaos (5 Engines)

| ID | Engine | Presets | Technology / Precision | Best Suited For | Honest Design Limits |
|---:|---|---:|---|---|---|
| 12 | **FM6** | 118 | 6-op DX7/DX1-style FM + user SysEx import (`float32`) | Electric pianos, FM bass, glassy bells, brass, classic DX banks | Steep index sweeps can alias mildly at extreme upper octaves |
| 27 | **CZ** | 40 | Casio CZ Phase Distortion (`float32`) | 80s digital brass, hollow basses, resonant bells, plucks | Bright synthetic edge; excels with chorus/delay |
| 77 | **CHEBYSHEV** | 26 | Polynomial harmonic waveshaping (`float32` + NEON) | Dynamic harmonic basses, glassy EP tines, dub chords, flutes | Sensitive to input gain/velocity — keep moderate drive on chords |
| 71 | **TZFM-LPG** | 24 | Through-Zero FM + Buchla Low-Pass Gate (`float32`) | West-Coast plucks, wooden bongos, snarling metallic leads | Percussive/organic bias; less suited for classic subtractive pads |
| 69 | **ATTRACTOR** | 26 | Nonlinear chaotic ODE attractors (`float32`) | Evolving unstable drones, sci-fi pitch/timbre drift, experimental leads | Unpredictable orbits by nature — intentionally non-static |

## Family 4 — Physical Modeling, Winds, Keys & Organs (14 Engines)

| ID | Engine | Presets | Technology / Precision | Best Suited For | Honest Design Limits |
|---:|---|---:|---|---|---|
| 58 | **FRODHES** | 32 | Physical electric piano, clav, wurli, RMI (`float32`) | Rhodes, Wurlitzer bark, Clav D6, prog keys, vibes, marimba | Focused on tine/reed/mallet electromechanical palette |
| 7 | **TONEWHEEL** | 55 | 9-drawbar Hammond B3 + Leslie + overdrive (`float32`) | Jazz B3, Gospel, Blues/Hard/Prog Rock organs, combo organs | Organ sustain physics; pair with `#56 NWDF` for heavier tube grit |
| 85 | **TAPE-TRON** | 33 | Mechanical tape-replay synth w/ 8 s strips (`float32` + NEON) | Mellotron violins/flutes/choirs, prog rock tape beds, haunting lofi | Deliberate vintage tape flutter, bandwidth & 8-second loop feel |
| 89 | **PIANO-PM** | 26 | 3-string stiff waveguide piano + sympathetic bus (`float32` + NEON) | Studio/concert grands, honky-tonk rock, ballad pianos, felt keys | Lighter than multi-GB sampled grands; shines for playable dynamic expressivity |
| 51 | **PHYS 2** | 130 | Waveguide + modal + 4×12 amp/cab + **`WG_ECHAR` Dual-Course Electro-Charango (480+480, 5 stages, Repique, Sustainiac)** + **10 String Articulations** (`float32` + fixed hybrid) | **Electro-Charango (12 evolutionary presets)**, **City Pop/Nu Metal guitars & slap/clank basses**, electric/rock guitars, acoustic/12-str/charango, ocarina, yaybahar, silk & bamboo | Dual-course split covers down to `~92.6 Hz` (`F#2`); single-string models cover down to `~45.9 Hz` (`F#1`, 7/8-string Drop-A) |
| 72 | **WIND-BOW** | 41 | Continuous-excitation bowed & reed waveguide (`float32`) | Expressive cellos, violins, woodwinds, City Pop alto sax, solo orchestral lines | Sensitive to breath/bow drive parameters at very low notes |
| 74 | **BRASS-LIP** | 35 | Nonlinear lip-reed brass bore waveguide (`float32`) | Trumpets, French horns, tubas, City Pop horn stabs, aggressive brass swells | Strong low-brass character; upper registers benefit from gentle EQ |
| 82 | **PLATE-2D** | 46 | 2D finite-difference modal plate/membrane (`float32` + NEON) | Handpans, gongs, Pelog/Slendro gamelan plates, metallic plates, tuned resonant percussion | CPU-heavier than 1D Karplus-Strong; authentic metallic overtones |
| 86 | **COLLIDE-NL** | 37 | Coupled nonlinear colliding resonators + `STK-SLP` stick-slip friction (`float32`) | Springs, struck bells, pure modal collisions, experimental percussive textures | Intentionally raw/nonlinear transients on high drive; cleaned broadband noise floor |
| 37 | **RINGS** | 48 | Mutable Instruments Rings (MIT, 6 modes, `float32`) | Modal chimes, sympathetic strings, inharmonic wires, reverbed plucks | Internal 4-voice polyphony cap by original design |
| 36 | **ELEM** | 52 | Mutable Instruments Elements (MIT, `float32`) | Bowed/blown/struck hybrid acoustic worlds, glassy textures, balanced upper register | Mono-to-stereo exciter/resonator; click-free bow pitch transitions |
| 38 | **BRAIDS** | 56 | Mutable Instruments Braids macro-osc (MIT, `float32`) | Iconic Eurorack timbres, folded leads, vowels, percussion | Classic 1-osc macro architecture; minimal modulation internally |
| 66 | **SCANNED** | 24 | Mass-spring scanned synthesis (`float32`) | Organic evolving drones, sweeping bowed metallic timbres | High mass-spring rates can introduce airy metallic harmonics |
| 65 | **PULSAR** | 40 | Pulsar train / micro-formant synthesis (`float32`) | Vocal-like leads, crisp glitches, elastic electronic plucks | Specialized rhythmic/formant character |

## Family 5 — Granular, Sampler & Vocoder (9 Engines)

| ID | Engine | Presets | Technology / Precision | Best Suited For | Honest Design Limits |
|---:|---|---:|---|---|---|
| 50 | **GRNSM** | 40 | Multi-grain granular cloud engine (`float32`) | Time-stretched pads, shimmering clouds, resampled audio (`op 95`) | Relies on source buffer/sample content |
| 39 | **BEADS** | 44 | Mutable Instruments Beads granular/delay (MIT, `float32`) | Lush textural washes, rhythmic micro-loops, freeze clouds | Best as texture/cloud source rather than tight dry bass |
| 4 | **SAMPLE** | 64 | Multi-zone sample/SoundFont ROM player (`float32`) | Acoustic layers, pianos, orchestral hits, user SF2/WAV packs | Quality scales directly with loaded SoundFont / Data Pack |
| 13 | **SLICE** | 24 | Transient-detect beat slicer + RAM resampler + soft-knee punch (`float32`) | Chopped breakbeats, live resampled loops, vocal stabs | Best with rhythmic/percussive audio loops; Padé soft-knee transient lift |
| 60 | **GRIMM** | 27 | Expressive multi-mode formant/texture engine (`float32`) | Moody dark pads, haunted voices, lo-fi cinematic beds | Atmospheric/dark voicing bias |
| 52 | **VOX PRO** | 82 | Multi-formant vocal & Khoomei overtone engine (`float32`) | Choirs, SATB harmony, Tuvan throat singing, microtonal vocals | Non-lexical singing/vowels; use `LYRIC-VOX` for articulated words |
| 54 | **LYRIC-VOX** | 27 | `72`-harmonic Fant-LF + parallel 5-formant Klatt-80 + G2P singing/lyric engine (`float32` + NEON) | Articulated EN/ES sung phrases, choir/monk textures, Hip-Hop vocal lines | Clearest in natural vocal registers (`C3–C5`); pair with `#57 SHFDN` for lush choir space |
| 79 | **LPC-BEND** | 30 | Linear Predictive Coding circuit-bent speech (`float32`) | Vintage Speak-&-Spell textures, robotic vocals, glitch speech | Deliberately airy/buzzy vintage LPC residual |
| 19 | **DRONE** | 38 | Multi-oscillator evolving sustain drone (`float32`) | Ambient monoliths, HOLD chords, meditation/film tension beds | Built for long sustain — pair with `CROSS-MORPH` for dramatic evolution |

## Family 6 — Bio-Acoustic, Organic & Percussion (6 Engines)

| ID | Engine | Presets | Technology / Precision | Best Suited For | Honest Design Limits |
|---:|---|---:|---|---|---|
| 62 | **FAUNA** | 94 | Bio-acoustic syrinx/vocal-tract creature engine (`float32`) | Birds, whales, insects, monsters, alien sound design | Specialized organic/FX synthesis |
| 73 | **TEXTURA** | 44 | Layered stochastic micro-texture + non-chirping bandpass droplets (`float32`) | Wind, rain, vinyl dust, cinematic risers, evolving beds | Noise/texture-forward by design; suppressed artificial bubble chirps |
| 64 | **NOISE PRO** | 64 | Filtered/pitched multi-topology noise & percussion (`float32`) | Hi-hats, risers, breath layers, experimental percussion | Non-tonal unless resonantly tuned |
| 34 | **DRUM-X** | 21 | Microtonic-style morphable drum synth (`float32`) | Heavy/Industrial/Prog Rock X kits, techno, glitch, breakbeats | Synthetic punch (no multi-velocity acoustic drum multi-samples) |
| 40 | **HEX** | 16 | 8-lane LXR-inspired digital drum synth (`float32`) | Crisp IDM, electro, futuristic drum kits | Electronic/digital drum palette |
| 10 | **DRUM** | 27 | 8-lane classic/acoustic/808/909/Afro-Peru/Rock kit (`float32`) | Arena/Classic/Punk Rock kits, BoomBap, 808/909, Afro-Peruvian | Fixed 8-lane map per preset; combine with `DRUM-X` for morphing |

## Family 7 — Modular, AI & User WASM (4 Engines)

| ID | Engine | Presets | Technology / Precision | Best Suited For | Honest Design Limits |
|---:|---|---:|---|---|---|
| 35 | **PLAITS** | 64 | Mutable Instruments Plaits 16+8 macro models (MIT, `float32`) | Swiss-army percussion, chords, FM, string, speech, analog | Single macro voice per note; use `MODULAR-X` for patch-cord routing |
| 88 | **MODULAR-X** | 52 | Moog-inspired modular patch-bay + modern modules (`float32` + NEON) | Complex custom patches, audio-rate FM, west/east-coast hybrids | Deliberately lightweight (not a full RackDroid/VCV clone) |
| 84 | **RAVE-AI** | 32 | Hybrid NPU/seqlock DDSP neural timbre engine (`float32` + NPU) | Neural morphing, spectral resynthesis, adaptive timbre transfer | **Full NPU inference requires Hexagon HTP / NeuroPilot APU**; CPU auto-disables gracefully with status badge |
| 63 | **USER DSP** | 34 | `wasm3` 3-ABI sandbox + **`12` embedded Faust/PlugData WASM presets (`22..33`)** + **`SYNTH-DSL`** (`float32`) | Custom `.wasm` modules, Heavy/Faust DSP, inline `saw() >> lpf()` scripts | Sandboxed CPU budget to preserve RT audio stability |

## Family 8 — Experimental, Spectral & Microsound (14 Engines)

| ID | Engine | Presets | Technology / Precision | Best Suited For | Honest Design Limits |
|---:|---|---:|---|---|---|
| 75 | **SUBHARM** | 26 | Subharmonic series divider synth (`float32`) | Polyrhythmic undertones, dark organ/brass beds, Subharmonicon vibes | Subharmonic ratios yield non-standard intervals when stacked high |
| 76 | **GENDYN** | 26 | Xenakis Dynamic Stochastic Synthesis (`float32`) | Avant-garde microsound, unpredictable metallic drones, IDM leads | Deliberately stochastic/unstable waveforms |
| 78 | **GLISSON** | 26 | Glisson granular pitch-glide cloud (`float32`) | Swarming swoops, sci-fi transitions, shimmering sweeps | Motion-heavy — less suited for static chords |
| 80 | **BYTEBEAT** | 26 | Mathematical expression waveform synth (exact integer) | Glitch, industrial, algorithmic chiptune, raw math expressions | Intentional raw integer quantization & aliasing |
| 81 | **PHASE-VOC** | 33 | Real-time phase-vocoder spectral freeze/morph (`float32`) | Spectral smears, icy choirs, endless harmonic freezes | Subtle transient smearing inherent to STFT phase vocoding |
| 83 | **WAVELET** | 26 | Multi-resolution wavelet packet synthesis (`float32` + NEON) | Crisp micro-transients, futuristic bells, hybrid glassy keys | Higher CPU load — NEON optimized |
| 87 | **SWARM-3D** | 40 | 3D boids swarm + HRTF binaural & **Ambisonics FOA/MagLS + VBAP** (`float32` + NEON) | Huge evolving stereo/3D clouds, spatial immersive beds | Higher CPU load — NEON optimized |
| 90 | **ADDITIVE-64** | 31 | 64/256/**512-partial** NEON additive w/ stereo spread + **Sethares Timbre-Scale Coupling** (`float32` + NEON) | Precision organ/bell/glass spectra, Bohlen-Pierce tritaves, Carlos Alpha, pure JI organs | Pure additive precision rather than analog saturation |
| 91 | **WASSERSTEIN** | 26 | 1D Optimal-Transport spectral morph (`float32`) | Smooth physically grounded spectral interpolation, septimal/xenharmonic drifts | Designed for spectral morphs rather than punchy drum hits |
| 92 | **PHISEM** | 24 | Physically Informed Stochastic Event Modeling (`float32`, deterministic PRNG) | Shakers, maracas, sleigh bells, wind chimes, particle collisions | Specialized stochastic percussion/texture engine |
| 93 | **ITER-MOD** | 24 | Iterated nonlinear function map synth (`float32`) | Fractals, chaotic metallic bells, bifurcating leads | High feedback ratios transition cleanly into chaos |
| 94 | **QUANTUM** | 24 | 1D unitary SSFM Schrödinger wavefunction + `TILT` LP/HP (`float32`) | Crystalline pads, distinct potential eigenmodes, evolving probability fringes | Abstract/ethereal character across 6 distinct potentials |
| 95 | **PORT-HAM** | 26 | IRCAM-inspired Port-Hamiltonian nonlinear resonator (`float32`) | Duffing strings, gongs, magnetic flux, 7-limit microtonal bows, **supports String Articulations** | Passive 2× oversampled physics — focused on nonlinear resonators |
| 96 | **MORPHO-RD** | 34 | True 2D toroidal Gray-Scott/FHN PDE + Wolfram CA (`R30/90/110/150`) + Walsh masks (`float32`) | Living morphogenetic pads, **10 A↔B & High-Impact presets**, `IMPACT (0..127)` & `PING-PONG A↔B` | Continuous evolution by design — tune `IMPACT` low for subtle anchors |

---

## Reserved & Retired Legacy Engine Slots (24 Slots — Aliased Automatically)

For full backwards compatibility with legacy project states and patches, the remaining 24 of 97 internal engine slots are handled transparently:
- **1 Reserved:** `#1 DIGITAL` (4-op legacy FM, enabled only when `FELUCCA_FM4=1`).
- **23 Retired Aliases** (routed transparently via `ul_engine_resolve_alias()` to modern Flagship-First replacements): legacy `LOFI`, `SVF-ANALOG`, `BASS-DRIVE`, `RODEO`, `FMX`, `TONE`, `HYBRID`, `NEURAL`, plus 15 consolidated wave/FM/granular/physical/analog sub-engine slots folded into `VA PRO`, `BS-MONO`, `SURGE`, `HYPER8`, `VITALIS`, `PHYS 2`, `VOX PRO`, and `DRUM`.

---

## Genre & Instrument Quick Matrix (incl. Rock Workstation)

| Genre / Target Sound | Primary Engine(s) | Recommended Companion FX / Tech |
|---|---|---|
| **Classic / Blues / Surf Rock Guitars** | `#51 PHYS 2` (`WG_EGTR`, `BLUES ROCK OVERDRV`, `CLASSIC MARSHAL CR`, `SURF TWANG SPRING`) | `#56 NWDF` (`BRIT`/`NEVE`), `#55 SPRNG`, `PICK ALT` / `SLIDE` / `FINGER` |
| **Hard Rock / Heavy / Thrash / Metal** | `#51 PHYS 2` (`ARENA POWER CHORD`, `HEAVY METAL STACK`, `THRASH PALM CHUG`), `#59 BS-MONO` | `#56 NWDF`, `#54 914FB`, `PALM MUTE` (AT) + `PINCH HRM` (MW) |
| **Shoegaze / Post-Rock / Indie / Grunge** | `#51 PHYS 2` (`SHOEGAZE WALL GTR`, `POST ROCK SWELL GTR`, `GRUNGE SEATTLE DIST`), `#85 TAPE-TRON` | `#55 SPRNG` + `#57 SHFDN`, `CROSS-MORPH` (`GTR ↔ STRINGS`) |
| **Rock Bass, Organs, Pianos & Prog Keys** | `#59 BS-MONO` (`ROCK P-BASS PICK`, `ROCK FUZZ BASS`, `PROG RICK BASS`), `#7 TONEWHEEL`, `#58 FRODHES`, `#89 PIANO-PM`, `#32 P5`, `#56 VA PRO` | `#56 NWDF` Leslie/tube drive + `#54 914FB` |
| **Rock & Hybrid Drum Kits** | `#10 DRUM` (`ARENA/CLASSIC/PUNK ROCK KIT`), `#34 DRUM-X` (`HEAVY/IND/PROG ROCK X`) | Master compressor + `OTT3B` (`#53`) |
| **Cross-Engine Hybrid Transformations** | Any **Track A ↔ Track B** via **`CROSS-MORPH`** (`DECK → DRAWERS ↗ → X-MORPH`) | `WASSER-OT`, `SPEC-4B`, `X-VOC`, `PING-PONG A↔B`, `NOTE ABA` |
| **Orchestral, World & Silk & Bamboo** | `#51 PHYS 2`, `#72 WIND-BOW`, `#74 BRASS-LIP`, `#89 PIANO-PM`, `#37 RINGS`, `#4 SAMPLE` | `#55 SPRNG` / hall reverb, `RASGUEO` / `STRUM D/U` |
| **Vocals & Sung Lyrics** | `#52 VOX PRO` (SATB / Khoomei), `#54 LYRIC-VOX` (articulated phrases), `#79 LPC-BEND` | Gentle chorus & hall reverb |
| **Experimental & Microsound** | `#96 MORPHO-RD`, `#95 PORT-HAM`, `#91 WASSERSTEIN`, `#88 MODULAR-X`, `#87 SWARM-3D`, `#83 WAVELET`, `#63 USER DSP` | `FL-SCRIPT`, `SYNTH-DSL`, `GENO-DNA`, `XYZ 1:1` |
