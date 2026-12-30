// SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
// SPDX-License-Identifier: Apache-2.0
import 'dart:math' as math;
import 'dart:typed_data';

import 'sound_card.dart';

/// Plays pink noise on the loudspeaker of a measurement. The volume is the one set on the computer.
class NoisePlayer {
  NoisePlayer(this.card, [this.output = '']);

  final SoundCard card;

  /// Id of the device; empty: the one the system uses.
  final String output;

  static const seconds = 60;

  void start() => card.play(output, pinkNoise());

  void stop() => card.silence();

  /// It still plays; throws when the loudspeaker was unplugged.
  void check() => card.checkPlaying();

  /// Plays while [measure] runs; it begins when the noise has settled.
  Future<T> during<T>(Future<T> Function() measure) async {
    start();
    try {
      await Future<void>.delayed(const Duration(milliseconds: 1500));
      final result = await measure();
      check();
      return result;
    } finally {
      stop();
    }
  }

  /// 48 kHz: the sum of random numbers that change half as often each (Voss-McCartney). It fades in over half a
  /// second.
  static Int16List pinkNoise([int seconds = seconds, int seed = 1]) {
    const rate = 48000, rows = 12;
    final out = Int16List(rate * seconds), random = math.Random(seed);
    final row = List<double>.generate(rows, (_) => random.nextDouble() - 0.5);
    var sum = row.reduce((a, b) => a + b);
    for (var i = 0; i < out.length; i++) {
      final k = i == 0 ? 0 : (i & -i).bitLength - 1; // how often i can be halved
      if (k < rows) {
        final v = random.nextDouble() - 0.5;
        sum += v - row[k];
        row[k] = v;
      }
      final v = (sum + random.nextDouble() - 0.5) * 32767 * 0.14 * math.min(1, i / (rate / 2));
      out[i] = v.round().clamp(-32767, 32767);
    }
    return out;
  }
}
