// SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
// SPDX-License-Identifier: Apache-2.0
import 'package:material_ui/material_ui.dart';

import '../../i18n/strings.g.dart';
import '../device/device.dart';
import '../device/fitting_run.dart';
import '../device/stage_run.dart';
import '../project/project.dart';
import '../sound/sound_setup.dart';
import '../theme.dart';
import 'connect_dialog.dart';
import 'run_dialog.dart';

/// Measures one fitting; it begins when the engineer has put the earphone on and says so.
class MeasureDialog extends StatelessWidget {
  const MeasureDialog(this.run, {super.key});

  final FittingRun run;

  /// Connects first when that is still to be done, and designs again afterwards.
  static Future<void> show(
    BuildContext context,
    Project project,
    Device device,
    SoundSetup sound,
    int fitting,
  ) async {
    if (!await ConnectDialog.ensure(context, project, device) || !context.mounted) return;
    final run = FittingRun(project, device, fitting, noise: sound.noise, ear: device.simulated ? null : sound.ear);
    await showDialog<void>(context: context, barrierDismissible: false, builder: (_) => MeasureDialog(run));
    run.dispose();
    if (project.canDesign) project.design().ignore();
  }

  @override
  Widget build(BuildContext context) {
    final t = context.t;
    return RunDialog(
      run,
      title: t.run.title(number: run.fitting),
      children: () => [
        Text(t.run.hint, style: Styles.body.copyWith(color: Tokens.textSecondary)),
        RunLine(run, Path.secondary, t.measure.secondary, hint: t.run.sweepHint(repeats: FittingRun.repeats)),
        RunLine(run, Path.primary, t.measure.primary, hint: t.run.noiseHint),
        RunLine(
          run,
          Path.passive,
          t.measure.passive,
          hint: run.ear == null ? t.run.passiveHint : t.run.passiveBeside,
          beside: run.states[Path.primary] == StageState.running,
        ),
      ],
    );
  }
}
