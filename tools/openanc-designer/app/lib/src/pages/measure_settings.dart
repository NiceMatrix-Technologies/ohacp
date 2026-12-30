// SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
// SPDX-License-Identifier: Apache-2.0
import 'package:material_ui/material_ui.dart';

import '../../i18n/strings.g.dart';
import '../device/fitting_run.dart';
import '../format.dart';
import '../sound/sound_setup.dart';
import '../theme.dart';
import '../widgets/basics.dart';
import 'sound_dialog.dart';

/// What the measurements are made with.
class MeasureSettings extends StatelessWidget {
  const MeasureSettings(this.sound, {super.key, this.simulated = false});

  final SoundSetup sound;

  /// The simulated earphone is not on any ear simulator of this desk.
  final bool simulated;

  @override
  Widget build(BuildContext context) {
    final t = context.t, input = simulated ? null : sound.input, c = sound.calibration;
    return Panel(
      title: t.measure.settings,
      trailing: Button(
        t.measure.setUp,
        small: true,
        onPressed: simulated ? null : () => SoundDialog.show(context, sound),
      ),
      child: Column(
        crossAxisAlignment: CrossAxisAlignment.stretch,
        children: [
          Fact(t.measure.earphoneMics, t.measure.sourceChannel),
          Fact(
            t.measure.earMic,
            input == null ? t.measure.none : t.measure.input(name: input.name, number: input.channel + 1),
          ),
          Fact(t.measure.speaker, sound.output?.name ?? t.measure.standardOutput),
          if (input != null)
            Fact(
              t.measure.calibration,
              c == null ? '–' : t.measure.calibrated(db: plain(c.db), day: day(t, c.at)),
            ),
          const SizedBox(height: 6),
          Labelled(t.measure.stimulus, Text(t.measure.sweep(repeats: FittingRun.repeats), style: Styles.body)),
        ],
      ),
    );
  }
}
