// SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
// SPDX-License-Identifier: Apache-2.0
import 'dart:math' as math;

/// A measured path: one file of measurements/ (freq_hz, re, im[, coherence]).
class Response {
  Response(this.frequencies, this.magnitude, this.phase, this.coherence);

  /// Null when a line cannot be read; the core refuses such a file as well.
  static Response? parse(String csv) {
    final f = <double>[], db = <double>[], phase = <double>[], coherence = <double>[];
    final lines = csv.split('\n');
    for (var i = 0; i < lines.length; i++) {
      final line = lines[i].trim();
      if (line.isEmpty || line.startsWith('#')) continue;
      final v = [for (final p in line.split(',')) double.tryParse(p.trim())];
      if (v.contains(null) || v.length < 3) {
        if (f.isEmpty && v.first == null) continue; // the heading
        return null;
      }
      if (f.isNotEmpty && v[0]! <= f.last) return null;
      f.add(v[0]!);
      db.add(10 * math.log(math.max(v[1]! * v[1]! + v[2]! * v[2]!, 1e-30)) / math.ln10);
      phase.add(math.atan2(v[2]!, v[1]!) * 180 / math.pi);
      coherence.add(v.length > 3 ? v[3]! : 1);
    }
    return f.isEmpty ? null : Response(f, db, phase, coherence);
  }

  /// Level in dB, phase in degrees from -180 to 180, coherence from 0 to 1.
  final List<double> frequencies, magnitude, phase, coherence;

  /// Mean level and lowest coherence from [lo] to [hi] Hz.
  ({double level, double coherence}) band(double lo, double hi) {
    var sum = 0.0, count = 0, low = 1.0;
    for (var i = 0; i < frequencies.length; i++) {
      if (frequencies[i] < lo || frequencies[i] > hi) continue;
      sum += magnitude[i];
      low = math.min(low, coherence[i]);
      count++;
    }
    return (level: count == 0 ? double.nan : sum / count, coherence: low);
  }
}

/// A fitting whose bass is much weaker than that of the others: the earphone probably did not seal.
class Leak {
  const Leak(this.fitting, this.dropDb, this.coherence);

  final int fitting;
  final double dropDb, coherence;

  static const limitDb = 5.0;

  /// The worst one of [responses] (fitting number to secondary path), leaving out [accepted]; null when all
  /// are alike or there are fewer than three to compare.
  static Leak? find(Map<int, Response> responses, Set<int> accepted) {
    if (responses.length < 3) return null;
    final bass = {for (final e in responses.entries) e.key: e.value.band(50, 200)};
    final levels = [for (final b in bass.values) b.level]..sort();
    final middle = levels[levels.length ~/ 2];
    Leak? worst;
    for (final e in bass.entries) {
      final drop = middle - e.value.level;
      if (drop >= limitDb && !accepted.contains(e.key) && drop > (worst?.dropDb ?? 0)) {
        worst = Leak(e.key, drop, e.value.coherence);
      }
    }
    return worst;
  }
}
