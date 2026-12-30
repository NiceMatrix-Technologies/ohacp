// SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
// SPDX-License-Identifier: Apache-2.0
import 'package:material_ui/material_ui.dart';

import '../../i18n/strings.g.dart';
import '../device/open_ear_run.dart';
import '../project/project.dart';
import '../sound/ear_microphone.dart';
import '../sound/noise_player.dart';
import '../theme.dart';
import 'run_dialog.dart';

/// Measures the ear simulator without the earphone, once per project.
class OpenEarDialog extends StatelessWidget {
  const OpenEarDialog(this.run, {super.key});

  final OpenEarRun run;

  static Future<void> show(BuildContext context, Project project, EarMicrophone ear, NoisePlayer noise) async {
    final run = OpenEarRun(project, ear, noise);
    await showDialog<void>(context: context, barrierDismissible: false, builder: (_) => OpenEarDialog(run));
    run.dispose();
    if (project.canDesign) project.design().ignore();
  }

  @override
  Widget build(BuildContext context) {
    final t = context.t;
    return RunDialog(
      run,
      title: t.openEar.title,
      children: () => [
        Text(t.openEar.hint, style: Styles.body.copyWith(color: Tokens.textSecondary)),
        RunLine(
          run,
          OpenEarStage.quiet,
          t.openEar.quiet,
          hint: t.openEar.quietHint(seconds: OpenEarRun.quietSeconds),
        ),
        RunLine(
          run,
          OpenEarStage.noise,
          t.openEar.noise,
          hint: t.openEar.noiseHint(seconds: OpenEarRun.noiseSeconds),
        ),
      ],
    );
  }
}
