// SPDX-License-Identifier: GPL-3.0-only
// Procedural Bubbling Brook (Minnaert Chirping Cavity Resonances + Stream Flow)
import("stdfaust.lib");

declare name "Bubbling Brook Faust";
declare author "FrankenLucca DSP Lab";

fastSin(f) = sin(2.0 * ma.PI * os.lf_sawpos(max(0.01, f)));

freq = hslider("freq", 520, 150, 2200, 0.1);
gain = hslider("gain", 0.74, 0, 1, 0.01);
gate = button("gate");

flowRate = hslider("Stream Flow[midi:ctrl 74]", 0.60, 0.1, 1.0, 0.01) : si.smoo;
bubbleSize = hslider("Bubble Chirp[midi:ctrl 71]", 0.65, 0.1, 1.0, 0.01) : si.smoo;
bedFoam = hslider("Water Bed", 0.35, 0.0, 1.0, 0.01) : si.smoo;

env = en.adsr(0.01, 0.25, 0.88, 0.35, gate);
onset = en.ar(0.001, 0.025, gate);

// Two irregular Minnaert bubble oscillators whose pitch chirps upward per pulse
t1 = max(onset, os.lf_imptrain(5.5 + 16.0 * flowRate));
t2 = max(onset * 0.85, os.lf_imptrain(7.3 + 19.0 * flowRate));
chirp1 = (1.0 - (t1 : fi.lowpass(1, 28.0))) * bubbleSize;
chirp2 = (1.0 - (t2 : fi.lowpass(1, 34.0))) * bubbleSize;

b1 = fastSin(min(4500.0, freq * (0.85 + 0.95 * (1.0 - chirp1)))) * (t1 : fi.lowpass(1, 45.0)) * 0.9;
b2 = fastSin(min(5000.0, freq * (1.28 + 1.05 * (1.0 - chirp2)))) * (t2 : fi.lowpass(1, 52.0)) * 0.85;

foamL = no.pink_noise : fi.resonbp(max(250.0, freq * 1.4), 1.4, 1.0) * (0.20 + 0.35 * bedFoam);
foamR = no.pink_noise : fi.resonbp(max(250.0, freq * 1.65), 1.4, 1.0) * (0.20 + 0.35 * bedFoam);

L = (b1 + b2 * 0.45 + foamL) * env * gain : ma.tanh * 0.72;
R = (b2 + b1 * 0.45 + foamR) * env * gain : ma.tanh * 0.72;
process = L, R;
