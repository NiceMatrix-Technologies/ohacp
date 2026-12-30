// SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
// SPDX-License-Identifier: Apache-2.0
//
// Draws the illustrative curves of the mockups. The curves are made-up shapes for the layout, not
// measurements or results of any design.
"use strict";

const NS = "http://www.w3.org/2000/svg";
const C = { accent: "#2563EB", warn: "#D97706", ok: "#16A34A", grey: "#94A3B8", text2: "#475569",
            border: "#E2E8F0", ink: "#0F172A" };

function el(tag, attrs, parent) {
  const e = document.createElementNS(NS, tag);
  for (const k in attrs) e.setAttribute(k, attrs[k]);
  if (parent) parent.appendChild(e);
  return e;
}

// plot(id, { ymin, ymax, ystep, fmin, fmax, series: [{ f: freq => dB, color, width, dash, lo, hi }] })
function plot(id, o) {
  const svg = document.getElementById(id);
  if (!svg) return; // the other mockup page
  const W = +svg.getAttribute("width"), H = +svg.getAttribute("height");
  svg.setAttribute("viewBox", `0 0 ${W} ${H}`);
  const L = 34, R = 8, T = 6, B = 18, pw = W - L - R, ph = H - T - B;
  const fmin = o.fmin || 20, fmax = o.fmax || 20000;
  const X = f => L + pw * Math.log(f / fmin) / Math.log(fmax / fmin);
  const Y = v => T + ph * (o.ymax - Math.max(o.ymin, Math.min(o.ymax, v))) / (o.ymax - o.ymin);
  for (let v = o.ymin; v <= o.ymax + 1e-9; v += o.ystep) {
    el("line", { x1: L, x2: W - R, y1: Y(v), y2: Y(v), stroke: v === 0 ? C.grey : C.border }, svg);
    el("text", { x: L - 4, y: Y(v) + 3, "text-anchor": "end", "font-size": 9, fill: C.text2 }, svg)
      .textContent = (v > 0 && !o.unsigned ? "+" : "") + v;
  }
  for (const [f, s] of [[50, "50"], [100, "100"], [200, "200"], [500, "500"], [1000, "1k"],
                        [2000, "2k"], [5000, "5k"], [10000, "10k"], [20000, "20k"]]) {
    if (f < fmin || f > fmax) continue;
    el("line", { x1: X(f), x2: X(f), y1: T, y2: T + ph, stroke: C.border }, svg);
    el("text", { x: X(f), y: H - 5, "text-anchor": "middle", "font-size": 9, fill: C.text2 }, svg)
      .textContent = s;
  }
  if (o.band) {
    el("rect", { x: X(o.band[0]), y: T, width: X(o.band[1]) - X(o.band[0]), height: ph,
                 fill: C.accent, "fill-opacity": 0.06 }, svg);
  }
  const N = 160, fs = [];
  for (let i = 0; i <= N; i++) fs.push(fmin * Math.pow(fmax / fmin, i / N));
  for (const s of o.series) {
    if (s.lo) {
      const up = fs.map(f => `${X(f)},${Y(s.hi(f))}`), dn = fs.slice().reverse().map(f => `${X(f)},${Y(s.lo(f))}`);
      el("polygon", { points: up.concat(dn).join(" "), fill: s.color, "fill-opacity": 0.14 }, svg);
    }
    if (s.f) {
      el("polyline", { points: fs.map(f => `${X(f)},${Y(s.f(f))}`).join(" "), fill: "none",
                       stroke: s.color, "stroke-width": s.width || 1.6, "stroke-dasharray": s.dash || "" }, svg);
    }
  }
}

const lg = f => Math.log2(f);
const bell = (f, fc, w) => Math.exp(-Math.pow(lg(f / fc), 2) / w);
const leak = (f, fc) => -10 * Math.log10(1 + Math.pow(fc / f, 2));

// Secondary path S (speaker -> error mic) for one fitting: leak corner fc.
const S = (fc, off) => f => 2 + off + 7 * bell(f, 5500, 0.35) - 14 * Math.max(0, lg(f / 9000)) + leak(f, fc);

// Predicted change at the inner microphone (dB, relative to ANC off).
const ffAtt = f => -22 * bell(f, 320, 3.2) + 2.2 * bell(f, 3200, 0.6);
const fbAtt = f => -11 * bell(f, 160, 1.8) + 1.6 * bell(f, 1500, 0.5);
const total = f => Math.max(-34, ffAtt(f) + fbAtt(f) * 0.8);
const measured = f => total(f) * 0.86 + 1.2 * Math.sin(lg(f) * 3.1);

// Feedback loop gain and the level transparency has to add (open ear minus worn earphone).
const loop = f => 12 * bell(f, 240, 2.6) - 4 - 9 * Math.max(0, lg(f / 900)) - 6 * Math.max(0, lg(50 / f));
const openEar = f => 2 + 16 / (1 + Math.pow(500 / f, 1.1)) + 6 * bell(f, 2800, 0.5);

window.addEventListener("DOMContentLoaded", () => {
  plot("s-paths", { ymin: -30, ymax: 15, ystep: 5, series: [
    { f: S(40, 0), color: C.accent }, { f: S(45, 0.6), color: C.accent },
    { f: S(38, -0.5), color: C.accent }, { f: S(190, -1.5), color: C.warn, width: 2.2, dash: "5 3" } ] });
  for (const id of ["ff-fit", "ff-17"]) plot(id, { ymin: -20, ymax: 20, ystep: 10, band: [80, 2000], series: [
    { f: f => 4 * lg(f / 300) * 0.6 - 2 + 5 * bell(f, 4500, 0.4), color: C.grey, width: 2.6 },
    { f: f => 4 * lg(f / 300) * 0.6 - 2 + 5 * bell(f, 4500, 0.4) - 7 * Math.max(0, lg(f / 2600))
               + 4 * Math.max(0, lg(60 / f)), color: C.accent } ] });
  for (const id of ["pred-att", "pred-17"]) plot(id, { ymin: -35, ymax: 10, ystep: 5, fmax: 10000, series: [
    { lo: f => total(f) - 3, hi: f => Math.min(total(f) + 3.5, total(f) * 0.75 + 2), color: C.accent },
    { f: ffAtt, color: C.grey, dash: "4 3" }, { f: fbAtt, color: C.warn, dash: "4 3" },
    { f: total, color: C.accent, width: 2.2 } ] });
  for (const id of ["meas-att", "meas-12", "meas-19"]) plot(id, { ymin: -35, ymax: 10, ystep: 5, fmax: 10000, series: [
    { f: total, color: C.grey, width: 2, dash: "5 3" },
    { lo: f => measured(f) - 2.5, hi: f => measured(f) + 2.5, color: C.ok },
    { f: measured, color: C.ok, width: 2.2 } ] });
  const open = f => 72 - 1.2 * lg(f / 1000) + 11 * bell(f, 2800, 0.5) - 5 * Math.max(0, lg(f / 9000));
  const worn = (fc, off) => f => open(f) + off - 24 / (1 + Math.pow(fc / f, 1.3)) - 5 * bell(f, 3000, 0.5);
  plot("ear-levels", { ymin: 30, ymax: 90, ystep: 10, unsigned: true, series: [
    { f: open, color: C.grey, width: 2, dash: "5 3" }, ...[[600, 0], [640, 0.8], [570, -0.7], [900, 1]].map(
      ([fc, off]) => ({ f: worn(fc, off), color: C.accent })) ] });
  const ear = f => measured(f) * 0.9 + 1.5 * bell(f, 1400, 0.4);
  plot("meas-ear", { ymin: -35, ymax: 10, ystep: 5, fmax: 10000, series: [
    { lo: f => ear(f) - 2.5, hi: f => ear(f) + 2.5, color: C.ok }, { f: ear, color: C.ok, width: 2.2 } ] });
  plot("fb-loop", { ymin: -30, ymax: 20, ystep: 10, band: [80, 800], series: [
    { lo: f => loop(f) - 2.5, hi: f => loop(f) + 2, color: C.accent },
    { f: loop, color: C.accent, width: 2.2 } ] });
  plot("tr-fit", { ymin: -5, ymax: 25, ystep: 5, band: [100, 6000], series: [
    { f: openEar, color: C.grey, width: 2.6 },
    { f: f => openEar(f) + 0.8 * Math.sin(lg(f) * 2.7) - 3 * Math.max(0, lg(f / 7000)), color: C.accent } ] });
  plot("pred-en", { ymin: -35, ymax: 10, ystep: 5, fmax: 10000, series: [
    { lo: f => total(f) - 3, hi: f => Math.min(total(f) + 3.5, total(f) * 0.75 + 2), color: C.accent },
    { f: ffAtt, color: C.grey, dash: "4 3" }, { f: fbAtt, color: C.warn, dash: "4 3" },
    { f: total, color: C.accent, width: 2.2 } ] });
  plot("ff-en", { ymin: -20, ymax: 20, ystep: 10, band: [80, 2000], series: [
    { f: f => 4 * lg(f / 300) * 0.6 - 2 + 5 * bell(f, 4500, 0.4), color: C.grey, width: 2.6 },
    { f: f => 4 * lg(f / 300) * 0.6 - 2 + 5 * bell(f, 4500, 0.4) - 7 * Math.max(0, lg(f / 2600))
               + 4 * Math.max(0, lg(60 / f)), color: C.accent } ] });
});
