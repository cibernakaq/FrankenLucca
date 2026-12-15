// SPDX-License-Identifier: GPL-3.0-only
// Procedural Rain on Tin Roof (Stochastic Droplet Impacts on Sheet Metal)
import("stdfaust.lib");

declare name "Rain Tin Roof Faust";
declare author "FrankenLucca DSP Lab";

freq = hslider("freq", 360, 110, 1600, 0.1);
gain = hslider("gain", 0.76, 0, 1, 0.01);
gate = button("gate");

density = hslider("Rain Density[midi:ctrl 74]", 0.58, 0.1, 1.0, 0.01) : si.smoo;
metalRing = hslider("Tin Ring[midi:ctrl 71]", 0.55, 0.1, 1.0, 0.01) : si.smoo;
splash = hslider("Splash Wash", 0.40, 0.0, 1.0, 0.01) : si.smoo;

env = en.adsr(0.01, 0.20, 0.90, 0.35, gate);
onset = en.ar(0.001, 0.025, gate);

// Dual asynchronous droplet trains + onset burst + high-frequency rain hiss
rA = 9.0 + 34.0 * density;
rB = 13.0 + 41.0 * density;
dropL = (onset * 0.8 + os.lf_imptrain(rA) * 0.7 + (abs(no.noise) > (0.985 - 0.03 * density)) * 0.45) * env;
dropR = (onset * 0.8 + os.lf_imptrain(rB) * 0.7 + (abs(no.noise) > (0.984 - 0.03 * density)) * 0.45) * env;

q = 12.0 + 44.0 * metalRing;
tinL = dropL : (_ <: (fi.resonbp(freq, q, 0.65), fi.resonbp(min(8500.0, freq * 1.62), q * 0.85, 0.45), fi.resonbp(min(9500.0, freq * 2.57), q * 0.7, 0.30)) :> _);
tinR = dropR : (_ <: (fi.resonbp(freq * 1.03, q, 0.65), fi.resonbp(min(8500.0, freq * 1.69), q * 0.85, 0.45), fi.resonbp(min(9500.0, freq * 2.64), q * 0.7, 0.30)) :> _);

wash = no.noise : fi.resonbp(3400.0, 1.2, 1.0) * (0.18 + 0.35 * splash) * env;
process = ((tinL + wash) * gain : ma.tanh * 0.68), ((tinR + wash * 0.95) * gain : ma.tanh * 0.68);
