// SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
// SPDX-License-Identifier: Apache-2.0
import 'package:material_ui/material_ui.dart';

import '../../i18n/strings.g.dart';
import '../device/device.dart';
import '../format.dart';
import '../project/project.dart';
import '../project/verification.dart';
import '../theme.dart';
import '../widgets/basics.dart';
import '../widgets/plot.dart';
import 'check_dialog.dart';
import 'connect_dialog.dart';
import 'export_panel.dart';
import 'measure_parts.dart';
import 'protection_dialog.dart';
import 'protection_panel.dart';

/// Step 4: the newest saved design, measured in the earphone, and the files for the firmware.
class VerifyPage extends StatelessWidget {
  const VerifyPage(this.project, this.device, {super.key, this.banner});

  final Project project;
  final Device device;
  final Widget? banner;

  @override
  Widget build(BuildContext context) {
    final t = context.t, design = project.designs.lastOrNull;
    final checks = design == null ? const <FittingCheck>[] : project.checks(design, checkedLevel);
    return PageFrame(
      title: t.step.verify,
      trailing: _device(t),
      banner: banner,
      left: [_measured(t, design, checks), _fittings(context, t, design, checks)],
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

  Widget _measured(Translations t, int? design, List<FittingCheck> checks) {
    final predicted = design == null
        ? const <(double, double)>[]
        : project.prediction(design, project.settings.levels.first.name);
    final f = checks.isEmpty ? const <double>[] : [for (final p in checks.first.curve) p.$1];
    List<double> over(double Function(Iterable<double>) of) => [
      for (var i = 0; i < f.length; i++) of([for (final c in checks) c.curve[i].$2]),
    ];
    return Panel(
      title: t.verify.measured,
      subtitle: t.design.atInnerMic,
      trailing: checks.isEmpty ? null : Tag(t.verify.badge, tone: Tone.good),
      child: Column(
        crossAxisAlignment: CrossAxisAlignment.stretch,
        children: [
          Stack(
            alignment: Alignment.center,
            children: [
              Plot(
                height: 190,
                low: -40,
                high: 15,
                step: 5,
                to: 10000,
                label: '${t.verify.measured} ${t.design.atInnerMic}',
                curves: [
                  if (predicted.isNotEmpty)
                    PlotLine(
                      [for (final p in predicted) p.$1],
                      [for (final p in predicted) p.$2],
                      color: Tokens.muted,
                      stroke: Stroke.dashed,
                    ),
                  if (checks.isNotEmpty) ...[
                    PlotLine.area(
                      f,
                      over((v) => v.reduce((a, b) => a < b ? a : b)),
                      over((v) => v.reduce((a, b) => a > b ? a : b)),
                      color: Tokens.success,
                    ),
                    PlotLine(
                      f,
                      over((v) => v.reduce((a, b) => a + b) / v.length),
                      color: Tokens.success,
                      stroke: Stroke.thick,
                    ),
                  ],
                ],
              ),
              if (checks.isEmpty) Tag(design == null ? t.verify.noDesign : t.verify.notMeasured),
            ],
          ),
          Legend([
            if (checks.isNotEmpty)
              LegendEntry(
                t.verify.average(count: checks.length),
                color: Tokens.success,
                stroke: Stroke.thick,
              ),
            if (predicted.isNotEmpty) LegendEntry(t.verify.designed, color: Tokens.muted, stroke: Stroke.dashed),
          ]),
        ],
      ),
    );
  }

  Widget _fittings(BuildContext context, Translations t, int? design, List<FittingCheck> checks) {
    final s = project.settings;
    Widget cell(String text, {TextStyle? style}) => Padding(
      padding: const EdgeInsets.symmetric(horizontal: 6, vertical: 6),
      child: Text(text, style: style ?? Styles.body.copyWith(fontSize: 12)),
    );
    final next = [for (var k = 1; k <= Project.most; k++) k]
        .where((k) => !checks.any((c) => c.fitting == k && c.noiseDba != null))
        .firstOrNull;
    return Panel(
      title: t.verify.perFitting,
      trailing: Button(
        t.verify.measureFitting(number: next ?? Project.most),
        primary: true,
        small: true,
        onPressed: design == null || next == null
            ? null
            : () => _connected(context, () => CheckDialog.show(context, project, device, design, next)),
      ),
      child: Column(
        crossAxisAlignment: CrossAxisAlignment.stretch,
        children: [
          Table(
            defaultVerticalAlignment: TableCellVerticalAlignment.middle,
            columnWidths: const {
              0: FlexColumnWidth(1),
              1: FlexColumnWidth(1.6),
              2: FlexColumnWidth(1.6),
              3: FlexColumnWidth(1.2),
              4: FlexColumnWidth(0.9),
            },
            border: const TableBorder(
              horizontalInside: BorderSide(color: Tokens.border),
              bottom: BorderSide(color: Tokens.border),
            ),
            children: [
              TableRow(
                children: [
                  for (final h in [t.measure.fitting, t.verify.mean, t.verify.boost, t.verify.noise, t.verify.result])
                    cell(h, style: Styles.label),
                ],
              ),
              for (final c in checks)
                TableRow(
                  children: [
                    cell('${c.fitting}'),
                    cell('${tenths(c.meanDb)} dB'),
                    cell(t.verify.boostValue(db: tenths(c.boostDb), frequency: frequency(c.boostHz))),
                    cell(c.noiseDba == null ? '–' : '${c.noiseDba! < 0 ? '' : '+'}${tenths(c.noiseDba!)} dB(A)'),
                    Padding(
                      padding: const EdgeInsets.all(5),
                      child: Align(
                        alignment: Alignment.centerLeft,
                        child: switch (c.passes(s)) {
                          true => Tag(t.verify.pass, tone: Tone.good),
                          false => Tag(t.verify.fail, tone: Tone.bad),
                          null => Tag(t.verify.pending),
                        },
                      ),
                    ),
                  ],
                ),
            ],
          ),
          const SizedBox(height: 8),
          Text(
            t.verify.criteria(
              reduction: plain(s.passReductionDb),
              boost: plain(s.passBoostDb),
              noise: plain(s.passNoiseDba),
            ),
            style: Styles.hint,
          ),
        ],
      ),
    );
  }
}
