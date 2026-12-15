// SPDX-License-Identifier: GPL-3.0-only
// Procedural Glass Wind Chimes (Inharmonic Modal Resonator Bank)
import("stdfaust.lib");

declare name "Glass Chimes Faust";
declare author "FrankenLucca DSP Lab";

fastSin(f) = sin(2.0 * ma.PI * os.lf_sawpos(max(0.01, f)));

freq = hslider("freq", 587.33, 180, 2600, 0.1);
gain = hslider("gain", 0.72, 0, 1, 0.01);
gate = button("gate");

shimmer = hslider("Shimmer[midi:ctrl 74]", 0.62, 0.0, 1.0, 0.01) : si.smoo;
strikeRate = hslider("Wind Gust[midi:ctrl 71]", 3.2, 0.5, 12.0, 0.1) : si.smoo;
ringQ = hslider("Crystal Ring", 0.78, 0.2, 0.98, 0.01) : si.smoo;

trigPulse = (en.ar(0.001, 0.012, gate) + os.lf_imptrain(max(0.5, strikeRate)) * 0.55) * en.asr(0.002, 1.0, 0.9, gate);
exc = (no.noise * 0.4 + fastSin(freq * 2.0) * 0.25) * trigPulse * gain;

qVal = 35.0 + 180.0 * ringQ;
c1 = exc : fi.resonbp(min(9000.0, freq * 1.000), qVal, 0.45);
c2 = exc : fi.resonbp(min(9000.0, freq * 1.756), qVal * 0.92, 0.36);
c3 = exc : fi.resonbp(min(9500.0, freq * 2.912), qVal * 0.85, 0.30 * (0.4 + 0.6 * shimmer));
c4 = exc : fi.resonbp(min(10000.0, freq * 4.385), qVal * 0.75, 0.24 * (0.2 + 0.8 * shimmer));

L = (c1 + c3 * 0.95 + c2 * 0.75 + c4 * 0.6) : ma.tanh * 0.75;
R = (c1 * 0.92 + c2 * 0.95 + c4 * 0.9 + c3 * 0.55) : ma.tanh * 0.75;
process = L, R;
