// SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
// SPDX-License-Identifier: Apache-2.0
import '../project/project.dart';
import '../sound/ear_microphone.dart';
import '../sound/noise_player.dart';
import 'stage_run.dart';

enum OpenEarStage { quiet, noise }

/// The ear simulator without the earphone: what transparency has to give back is the difference to this.
class OpenEarRun extends StageRun<OpenEarStage> {
  OpenEarRun(Project project, this.ear, this.noise) : super(project, null, OpenEarStage.values);

  final EarMicrophone ear;
  final NoisePlayer noise;

  static const quietSeconds = 3, noiseSeconds = 15;

  String get _recording => project.path('recordings', 'O.wav');
  String get _quiet => project.path('recordings', 'O-quiet.wav');

  @override
  void prepare() => project.retire(1, paths: {Path.open});

  @override
  Future<void> run(OpenEarStage stage) async {
    try {
      await ear.open();
      if (stage == OpenEarStage.quiet) return await _record(_quiet, quietSeconds);
      await noise.during(() => _record(_recording, noiseSeconds));
    } finally {
      ear.close();
    }
    await ear.level(_recording, _quiet, project.path('measurements', Path.open.file(1)));
  }

  Future<void> _record(String wav, int seconds) =>
      ear.record(wav, seconds, progress: (done) => report(done, seconds), cancelled: () => cancelled);
}
