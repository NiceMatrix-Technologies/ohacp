// SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
// SPDX-License-Identifier: Apache-2.0
import 'package:material_ui/material_ui.dart';

import '../../i18n/strings.g.dart';
import '../device/device.dart';
import '../format.dart';
import '../project/project.dart';
import '../project/verification.dart';
import '../sound/sound_setup.dart';
import '../theme.dart';
import '../widgets/basics.dart';
import 'check_dialog.dart';
import 'connect_dialog.dart';
import 'export_panel.dart';
import 'fittings_panel.dart';
import 'measure_parts.dart';
import 'measured_panel.dart';
import 'protection_dialog.dart';
import 'protection_panel.dart';

/// Step 4: the newest saved design, measured in the earphone, and the files for the firmware.
class VerifyPage extends StatelessWidget {
  const VerifyPage(this.project, this.device, this.sound, {super.key, this.banner});

  final Project project;
  final Device device;
  final SoundSetup sound;
  final Widget? banner;

  @override
  Widget build(BuildContext context) {
    final t = context.t, design = project.designs.lastOrNull;
    final checks = design == null ? const <FittingCheck>[] : project.checks(design, checkedLevel);
    return PageFrame(
      title: t.step.verify,
      trailing: _device(t),
      banner: banner,
      left: [
        MeasuredPanel(project, design, checks),
        FittingsPanel(
          project.settings,
          checks,
          onMeasure: design == null
              ? null
              : (k) => _connected(context, () => CheckDialog.show(context, project, device, sound, design, k)),
        ),
      ],
      right: [
        ProtectionPanel(
          design == null ? const {} : project.protection(design, checkedLevel),
          onStart: design == null
              ? null
              : (tests) => _connected(context, () => ProtectionDialog.show(context, project, device, design, tests)),
        ),
        ExportPanel(project, design),
      ],
      side: 340,
    );
  }

  /// Connects first when that is still to be done.
  Future<void> _connected(BuildContext context, Future<void> Function() then) async {
    if (await ConnectDialog.ensure(context, project, device) && context.mounted) await then();
  }

  Widget _device(Translations t) {
    if (device.state != DeviceState.connected) return DeviceLine(project, device);
    final loaded = device.loaded, first = project.settings.levels.first.name;
    return Row(
      mainAxisSize: MainAxisSize.min,
      children: [
        Tag(loaded == null ? t.device.notLoaded : t.device.loaded, tone: loaded == null ? Tone.plain : Tone.good),
        if (loaded != null) ...[
          const SizedBox(width: 8),
          Text(
            t.device.loadedDetail(design: loaded.design, level: levelName(t, first)),
            style: Styles.hint,
          ),
        ],
      ],
    );
  }
}
