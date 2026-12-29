// SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
// SPDX-License-Identifier: Apache-2.0
import '../core/oad.dart';
import '../project/project.dart';
import '../project/verification.dart';
import 'device.dart';
import 'stage_run.dart';

/// Records while the engineer does something to the earphone, and looks for howling in it.
class ProtectionRun extends StageRun<ProtectionTest> {
  ProtectionRun(Project project, Device device, this.design, this.test) : super(project, device, [test]);

  static const seconds = 10;

  final int design;
  final ProtectionTest test;

  /// What was recorded; it counts when the engineer has said what was to be heard.
  ProtectionCheck? result;

  @override
  void prepare() => project.retireCheck(design, checkedLevel, 'protection-${test.name}');

  @override
  Future<void> run(ProtectionTest stage) async {
    final got = await record('protect', seconds, {
      'design': design,
      'what': checkedLevel,
      'test': test.name,
      'seconds': seconds,
    });
    final howl = await Oad.howl(got['wav'] as String);
    result = ProtectionCheck(
      longestMs: (howl['longest_ms'] as num).toDouble(),
      fallsMs: (howl['falls_ms'] as num).toDouble(),
      stopped: got['stopped'] as bool,
    );
  }

  /// Keeps the result with the answer.
  void answer({required bool heard}) {
    result!.answered(heard: heard).save(project.folder, design, checkedLevel, test);
    project.readFiles();
  }

  /// Once more from the beginning.
  Future<void> again() {
    result = null;
    reset();
    return start();
  }
}
