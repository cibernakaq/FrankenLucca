// SPDX-License-Identifier: GPL-3.0-only
// Procedural Wood Knock / Modal Woodblock in Faust
import("stdfaust.lib");

declare name "Wood Knock Faust";
declare author "FrankenLucca DSP Lab";

freq = hslider("freq", 415.30, 90, 1800, 0.1);
gain = hslider("gain", 0.80, 0, 1, 0.01);
gate = button("gate");

malletHard = hslider("Mallet Hardness[midi:ctrl 74]", 0.65, 0.1, 1.0, 0.01) : si.smoo;
cavity = hslider("Body Cavity[midi:ctrl 71]", 0.60, 0.1, 1.0, 0.01) : si.smoo;
repeatHz = hslider("Knock Rate", 4.0, 0.0, 14.0, 0.1) : si.smoo;

trig = max(en.ar(0.001, 0.010, gate), os.lf_imptrain(max(0.1, repeatHz)) * (repeatHz > 0.2)) * en.asr(0.001, 1.0, 0.25, gate);
mallet = (no.noise : fi.lowpass(1, 1200.0 + 5200.0 * malletHard)) * trig * gain;

q = 18.0 + 48.0 * cavity;
b1 = mallet : fi.resonbp(max(80.0, freq), q, 0.80);
b2 = mallet : fi.resonbp(min(8500.0, freq * 2.58), q * 0.75, 0.42 * malletHard);
b3 = mallet : fi.resonbp(min(9500.0, freq * 4.91), q * 0.50, 0.22 * malletHard);

body = (b1 + b2 + b3) : ma.tanh * 0.78;
process = body <: (_, *(0.90) + fi.resonbp(max(90.0, freq * 1.02), q * 0.6, 0.18));
