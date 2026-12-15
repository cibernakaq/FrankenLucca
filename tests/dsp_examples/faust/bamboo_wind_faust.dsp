// SPDX-License-Identifier: GPL-3.0-only
// Procedural Bamboo Wind (Blown Breath + Hollow Wood Tube Resonances)
import("stdfaust.lib");

declare name "Bamboo Wind Faust";
declare author "FrankenLucca DSP Lab";

fastSin(f) = sin(2.0 * ma.PI * os.lf_sawpos(max(0.01, f)));
fastTri(f) = (abs(os.lf_sawpos(max(0.01, f)) * 4.0 - 2.0) - 1.0);

freq = hslider("freq", 293.66, 80, 1400, 0.1);
gain = hslider("gain", 0.74, 0, 1, 0.01);
gate = button("gate");

airFlow = hslider("Air Pressure[midi:ctrl 74]", 0.60, 0.1, 1.0, 0.01) : si.smoo;
hollow = hslider("Tube Hollow[midi:ctrl 71]", 0.72, 0.2, 1.0, 0.01) : si.smoo;
vibrato = hslider("Wind Flutter", 0.28, 0.0, 1.0, 0.01) : si.smoo;

env = en.adsr(0.02, 0.35, 0.82, 0.45, gate);
lfo = 1.0 + 0.018 * vibrato * fastSin(4.4);
breath = no.pink_noise : fi.resonbp(min(6000.0, freq * 1.45), 1.8, 1.0) * (0.45 + 0.55 * airFlow);
edgeTone = fastTri(max(60.0, freq * lfo)) * (0.28 + 0.32 * airFlow);

src = (breath + edgeTone) * env * gain;
t1 = src : fi.resonbp(max(60.0, freq * lfo), 16.0 + 48.0 * hollow, 0.75);
t2 = src : fi.resonbp(min(8000.0, freq * 2.02 * lfo), 14.0 + 36.0 * hollow, 0.40);
t3 = src : fi.resonbp(min(9000.0, freq * 3.11 * lfo), 12.0 + 28.0 * hollow, 0.26);

sig = (t1 + t2 + t3 + breath * 0.20) : ma.tanh * 0.56;
sigR = (sig * 0.88 + (sig : fi.resonbp(max(70.0, freq * 1.015 * lfo), 14.0, 0.22))) : ma.tanh * 0.72;
process = sig, sigR;
