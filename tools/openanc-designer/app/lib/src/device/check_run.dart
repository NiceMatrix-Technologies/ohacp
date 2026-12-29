// SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
// SPDX-License-Identifier: Apache-2.0
import '../project/project.dart';
import '../project/verification.dart';
import 'device.dart';
import 'noise_player.dart';
import 'stage_run.dart';

enum CheckStage { load, noise, quiet }

/// Measures what a saved design does in the earphone, in one fitting: the loudspeaker noise with the noise
/// cancellation off and on, then the same in silence.
class CheckRun extends StageRun<CheckStage> {
  CheckRun(Project project, Device device, this.design, this.fitting, {NoisePlayer? noise})
    : _noise = noise ?? NoisePlayer(),
      super(project, device, CheckStage.values);

  static const noiseSeconds = 10, quietSeconds = 5;

  /// The noise has to be so much louder than the silence, dB; else neither of the two says anything.
  static const least = 15.0;

  final int design, fitting;
  final NoisePlayer _noise;
  double _loud = 0;

  @override
  void prepare() => project.retireCheck(design, checkedLevel, '$fitting-');

  @override
  Future<void> run(CheckStage stage) async {
    switch (stage) {
      case CheckStage.load:
        await device.run('load', values: {'design': design, 'what': checkedLevel});
      case CheckStage.noise:
        _loud = await _noise.during(() => _check(noiseSeconds, quiet: false));
      case CheckStage.quiet:
        final left = _loud - await _check(quietSeconds, quiet: true);
        if (left >= least) return;
        project.retireCheck(design, checkedLevel, '$fitting-');
        reset();
        throw DeviceException('noise_weak', '${left.toStringAsFixed(1)} dB');
    }
  }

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
