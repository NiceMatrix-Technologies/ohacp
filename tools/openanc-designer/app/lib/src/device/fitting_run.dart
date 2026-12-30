// SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
// SPDX-License-Identifier: Apache-2.0
import 'dart:async';

import '../core/oad.dart';
import '../project/project.dart';
import '../sound/ear_microphone.dart';
import '../sound/noise_player.dart';
import 'device.dart';
import 'stage_run.dart';

/// Measures everything of one fitting while the earphone is not touched: first the earphone plays sweeps, then
/// the loudspeaker noise, which the ear simulator hears as well when there is one. All paths have to come from the
/// same fitting, so what was there of it is put aside.
class FittingRun extends StageRun<Path> {
  FittingRun(Project project, Device device, this.fitting, {required this.noise, this.ear})
    : super(project, device, const [
        Path.secondary,
        Path.primary,
        Path.passive,
      ], skipped: ear == null ? const {Path.passive} : const {});

  final int fitting;
  final NoisePlayer noise;
  final EarMicrophone? ear;

  static const sweepSeconds = 4, repeats = 2, noiseSeconds = 15, quietSeconds = 2;

  /// Quietly first; once more, louder, when the earphone hardly heard itself.
  static const sweepLevels = [-20, -14];
  static const minSweepCoherence = 0.9, minNoiseCoherence = 0.6;

  /// While the noise is recorded, and after it until the levels are calculated.
  EarCompanion? _companion;

  @override
  void prepare() => project.retire(
    fitting,
    paths: {Path.secondary, Path.primary, if (ear != null) Path.passive},
  );

  @override
  Future<void> run(Path stage) => switch (stage) {
    Path.secondary => _sweep(),
    Path.primary => _noiseFromOutside(),
    _ => _passive(),
  };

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

  Future<void> _noiseFromOutside() async {
    if (ear != null) {
      beside(Path.passive, StageState.running);
      _companion = EarCompanion(ear!, [_recording]);
      await _open(_companion!);
    }
    try {
      await noise.during(() async {
        final coherence = await _measure('noise', noiseSeconds, {'seconds': noiseSeconds});
        if (coherence < minNoiseCoherence) {
          project.retire(fitting, paths: {Path.primary});
          throw DeviceException('noise_weak', 'coherence ${coherence.toStringAsFixed(2)}');
        }
      });
    } on Object {
      _companion = null;
      rethrow;
    } finally {
      ear?.close();
      if (ear != null) beside(Path.passive, StageState.waiting);
    }
  }

  /// The silence before the noise. Without the ear simulator the earphone is measured all the same.
  Future<void> _open(EarCompanion companion) async {
    try {
      await ear!.open();
      await ear!.record(_quiet, quietSeconds, cancelled: () => cancelled);
    } on DeviceException catch (e) {
      if (e.code == 'cancelled') rethrow;
      companion.problem = e;
    }
  }

  @override
  void onPhase(bool fetching) => _companion?.follow(fetching);

  /// The levels of what was recorded beside the primary path; when that failed, once more without the earphone.
  Future<void> _passive() async {
    final companion = _companion;
    _companion = null;
    if (companion == null) {
      await _again();
    } else if (!companion.complete) {
      throw companion.problem ?? const DeviceException('sound_lost', 'nothing recorded');
    }
    await ear!.level(_recording, _quiet, project.path('measurements', Path.passive.file(fitting)));
  }

  Future<void> _again() async {
    project.retire(fitting, paths: {Path.passive});
    if (device!.state == DeviceState.connected) await device!.run('off');
    try {
      await ear!.open();
      await ear!.record(_quiet, quietSeconds, cancelled: () => cancelled);
      await noise.during(
        () => ear!.record(
          _recording,
          noiseSeconds,
          progress: (done) => report(done, noiseSeconds),
          cancelled: () => cancelled,
        ),
      );
    } finally {
      ear!.close();
    }
  }

  String get _recording => project.path('recordings', '${Path.passive.letter}$fitting.wav');
  String get _quiet => project.path('recordings', '${Path.passive.letter}$fitting-quiet.wav');

  /// Returns the lowest coherence between 100 Hz and 1 kHz.
  Future<double> _measure(String command, int seconds, Map<String, Object> values) async {
    final result = await record(command, seconds, {'fitting': fitting, ...values});
    final path = await Oad.path(result['wav'] as String, result['csv'] as String);
    return (path['coherence'] as num).toDouble();
  }
}
