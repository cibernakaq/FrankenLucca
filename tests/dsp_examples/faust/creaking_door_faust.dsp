// SPDX-License-Identifier: GPL-3.0-only
// Procedural Stick-Slip Modal Creaking Door in Faust
import("stdfaust.lib");

declare name "Creaking Door Faust";
declare author "FrankenLucca DSP Lab";

fastSin(f) = sin(2.0 * ma.PI * os.lf_sawpos(max(0.01, f)));

freq = hslider("freq", 110, 40, 880, 0.1);
gain = hslider("gain", 0.7, 0, 1, 0.01);
gate = button("gate");

tension = hslider("Hinge Tension[midi:ctrl 74]", 0.52, 0.05, 1.0, 0.01) : si.smoo;
creakRate = hslider("Creak Speed[midi:ctrl 71]", 6.5, 1.0, 22.0, 0.1) : si.smoo;
woodBody = hslider("Wood Resonance", 0.65, 0.1, 1.0, 0.01) : si.smoo;

env = en.adsr(0.005, 0.25, 0.85, 0.18, gate);

// Irregular stick-slip pulse train + initial onset burst driving a modal wood panel bank
rateJitter = creakRate * (1.0 + 0.38 * fastSin(1.7) + 0.22 * fastSin(4.3));
slipImp = max(en.ar(0.001, 0.020, gate), os.lf_imptrain(max(0.5, rateJitter))) * (0.4 + 0.6 * tension);
scrapeNoise = no.noise : fi.resonbp(950.0 + 1800.0 * tension, 2.8, 1.0) * (0.28 + 0.45 * tension);
exciter = (slipImp + scrapeNoise * 0.45) * env * gain;

// Inharmonic hinge + wood panel modal resonators
m1 = exciter : fi.resonbp(max(45.0, freq * 1.00), 18.0 + 25.0 * woodBody, 0.55);
m2 = exciter : fi.resonbp(max(60.0, freq * 2.41), 16.0 + 20.0 * woodBody, 0.42);
m3 = exciter : fi.resonbp(max(80.0, freq * 4.17), 14.0 + 18.0 * woodBody, 0.30);
m4 = exciter : fi.resonbp(min(7000.0, freq * 6.83), 12.0 + 14.0 * woodBody, 0.20);

body = (m1 + m2 + m3 + m4) : fi.lowpass(1, 5200.0) : ma.tanh * 0.65;
process = body <: (_, *(0.94) + fi.resonbp(max(90.0, freq * 1.5), 10.0, 0.12));
