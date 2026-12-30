// SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
// SPDX-License-Identifier: Apache-2.0
import 'package:material_ui/material_ui.dart';

import '../../i18n/strings.g.dart';
import '../device/check_run.dart';
import '../device/device.dart';
import '../format.dart';
import '../project/project.dart';
import '../sound/sound_setup.dart';
import '../theme.dart';
import 'run_dialog.dart';

/// Measures what a design does in one fitting.
class CheckDialog extends StatelessWidget {
  const CheckDialog(this.run, {super.key});

  final CheckRun run;

  static Future<void> show(
    BuildContext context,
    Project project,
    Device device,
    SoundSetup sound,
    int design,
    int fitting,
  ) async {
    final ear = device.simulated ? null : sound.ear;
    final run = CheckRun(project, device, design, fitting, noise: sound.noise, ear: ear);
    await showDialog<void>(context: context, barrierDismissible: false, builder: (_) => CheckDialog(run));
    run.dispose();
  }

  @override
  Widget build(BuildContext context) {
    final t = context.t, level = levelName(t, run.project.settings.levels.first.name);
    return RunDialog(
      run,
      title: t.check.title(number: run.fitting),
      children: () => [
        Text(t.run.hint, style: Styles.body.copyWith(color: Tokens.textSecondary)),
        RunLine(
          run,
          CheckStage.load,
          t.check.load,
          hint: t.check.loadHint(design: run.design, level: level),
        ),
        RunLine(run, CheckStage.noise, t.check.noise, hint: t.check.noiseHint),
        RunLine(run, CheckStage.quiet, t.check.quiet, hint: t.check.quietHint),
      ],
    );
  }
}
