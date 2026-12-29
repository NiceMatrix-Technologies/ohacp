// SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
// SPDX-License-Identifier: Apache-2.0
import 'dart:async';

import '../core/oad.dart';
import '../project/project.dart';
import 'device.dart';
import 'noise_player.dart';
import 'stage_run.dart';

/// Measures everything of one fitting while the earphone is not touched: first the earphone plays sweeps, then
/// the loudspeaker noise. Both paths have to come from the same fitting, so what was there of it is put aside.
class FittingRun extends StageRun<Path> {
  /// The ear simulator needs a sound card, which the app does not use yet.
  FittingRun(Project project, Device device, this.fitting, {NoisePlayer? noise})
    : _noise = noise ?? NoisePlayer(),
      super(project, device, const [Path.secondary, Path.primary, Path.passive], skipped: const {Path.passive});

  final int fitting;
  final NoisePlayer _noise;

  static const sweepSeconds = 4, repeats = 2, noiseSeconds = 15;

  /// Quietly first; once more, louder, when the earphone hardly heard itself.
  static const sweepLevels = [-20, -14];
  static const minSweepCoherence = 0.9, minNoiseCoherence = 0.6;

  @override
  void prepare() => project.retire(fitting);

  @override
  Future<void> run(Path stage) => stage == Path.secondary ? _sweep() : _noiseFromOutside();

  Future<void> _sweep() async {
    for (final level in sweepLevels) {
      final coherence = await _measure('sweep', sweepSeconds * repeats, {
        'seconds': sweepSeconds,
        'repeats': repeats,
        'level_dbfs': level,
      });
      if (coherence >= minSweepCoherence || level == sweepLevels.last) return;
      project.retire(fitting, paths: {Path.secondary});
    }
  }

  Future<void> _noiseFromOutside() => _noise.during(() async {
    final coherence = await _measure('noise', noiseSeconds, {'seconds': noiseSeconds});
    if (coherence < minNoiseCoherence) {
      project.retire(fitting, paths: {Path.primary});
      throw DeviceException('noise_weak', 'coherence ${coherence.toStringAsFixed(2)}');
    }
  });

  /// Returns the lowest coherence between 100 Hz and 1 kHz.
  Future<double> _measure(String command, int seconds, Map<String, Object> values) async {
    final result = await record(command, seconds, {'fitting': fitting, ...values});
    final path = await Oad.path(result['wav'] as String, result['csv'] as String);
    return (path['coherence'] as num).toDouble();
  }
}
