// SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
// SPDX-License-Identifier: Apache-2.0
import 'dart:convert';
import 'dart:io';

import '../project/project.dart';
import '../project/verification.dart';
import '../sound/ear_microphone.dart';
import '../sound/noise_player.dart';
import 'device.dart';
import 'stage_run.dart';

enum CheckStage { load, noise, quiet }

/// Measures what a saved design does in the earphone, in one fitting: the loudspeaker noise with the noise
/// cancellation off and on, then the same in silence. The ear simulator, when there is one, hears the noise too.
class CheckRun extends StageRun<CheckStage> {
  CheckRun(Project project, Device device, this.design, this.fitting, {required this.noise, this.ear})
    : super(project, device, CheckStage.values);

  static const noiseSeconds = 10, quietSeconds = 5;

  /// The noise has to be so much louder than the silence, dB; else neither of the two says anything.
  static const least = 15.0;

  final int design, fitting;
  final NoisePlayer noise;
  final EarMicrophone? ear;
  double _loud = 0;
  EarCompanion? _companion;

  @override
  void prepare() => project.retireCheck(design, checkedLevel, '$fitting-');

  @override
  Future<void> run(CheckStage stage) async {
    switch (stage) {
      case CheckStage.load:
        await device!.run('load', values: {'design': design, 'what': checkedLevel});
      case CheckStage.noise:
        await _withEar(() async => _loud = await noise.during(() => _check(noiseSeconds, quiet: false)));
      case CheckStage.quiet:
        final left = _loud - await _check(quietSeconds, quiet: true);
        if (left >= least) return;
        project.retireCheck(design, checkedLevel, '$fitting-');
        reset();
        throw DeviceException('noise_weak', '${left.toStringAsFixed(1)} dB');
    }
  }

  Future<void> _withEar(Future<void> Function() measure) async {
    final ear = this.ear;
    if (ear == null) return measure();
    final [off, on] = [
      for (final s in const ['off', 'on']) _file('ear-$s.wav'),
    ];
    try {
      await ear.open();
      final companion = _companion = EarCompanion(ear, [off, on]);
      await measure();
      if (!companion.complete) throw companion.problem ?? const DeviceException('sound_lost', 'nothing recorded');
      final change = await ear.change(off, on)
        ..remove('ok');
      File(_file('ear.json')).writeAsStringSync('${jsonEncode(change)}\n', flush: true);
    } on Exception {
      project.retireCheck(design, checkedLevel, '$fitting-'); // both places belong to one recording
      rethrow;
    } finally {
      _companion = null;
      ear.close();
    }
  }

  String _file(String what) => project.path('verification', '$design-$checkedLevel/$fitting-$what');

  @override
  void onPhase(bool fetching) => _companion?.follow(fetching);

  /// The level at the outer microphone, dB.
  Future<double> _check(int seconds, {required bool quiet}) async {
    final result = await record('check', 2 * seconds, {
      'design': design,
      'what': checkedLevel,
      'fitting': fitting,
      'quiet': quiet,
      'seconds': seconds,
    });
    return (result['outer_db'] as num).toDouble();
  }
}
