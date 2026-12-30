// SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
// SPDX-License-Identifier: Apache-2.0
import 'package:material_ui/material_ui.dart';

import '../../i18n/strings.g.dart';
import '../project/project.dart';
import '../project/verification.dart';
import '../theme.dart';
import '../widgets/basics.dart';
import '../widgets/plot.dart';

/// What a design changes in the earphone: at the inner microphone, and at the eardrum when there was an ear
/// simulator.
class MeasuredPanel extends StatefulWidget {
  const MeasuredPanel(this.project, this.design, this.checks, {super.key});

  final Project project;
  final int? design;
  final List<FittingCheck> checks;

  @override
  State<MeasuredPanel> createState() => _MeasuredPanelState();
}

class _MeasuredPanelState extends State<MeasuredPanel> {
  bool _atEar = false;

  @override
  Widget build(BuildContext context) {
    final t = context.t, design = widget.design, checks = widget.checks;
    final ears = [for (final c in checks) ?c.ear?.curve], ear = _atEar && ears.isNotEmpty;
    final curves = ear ? ears : [for (final c in checks) c.curve];
    // The prediction is for the inner microphone.
    final predicted = design == null || ear
        ? const <(double, double)>[]
        : widget.project.prediction(design, widget.project.settings.levels.first.name);
    final f = curves.isEmpty ? const <double>[] : [for (final p in curves.first) p.$1];
    List<double> over(double Function(Iterable<double>) of) => [
      for (var i = 0; i < f.length; i++) of([for (final c in curves) c[i].$2]),
    ];
    final place = ear ? t.verify.atEarHint : t.design.atInnerMic;
    return Panel(
      title: t.verify.measured,
      subtitle: place,
      trailing: ears.isNotEmpty
          ? SizedBox(
              width: 210,
              child: Segments(
                options: {false: t.verify.atInner, true: t.verify.atEar},
                selected: ear,
                onSelected: (v) => setState(() => _atEar = v),
              ),
            )
          : checks.isEmpty
          ? null
          : Tag(t.verify.badge, tone: Tone.good),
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
                label: '${t.verify.measured} $place',
                curves: [
                  if (predicted.isNotEmpty)
                    PlotLine(
                      [for (final p in predicted) p.$1],
                      [for (final p in predicted) p.$2],
                      color: Tokens.muted,
                      stroke: Stroke.dashed,
                    ),
                  if (curves.isNotEmpty) ...[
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
            if (curves.isNotEmpty)
              LegendEntry(
                t.verify.average(count: curves.length),
                color: Tokens.success,
                stroke: Stroke.thick,
              ),
            if (predicted.isNotEmpty) LegendEntry(t.verify.designed, color: Tokens.muted, stroke: Stroke.dashed),
          ]),
        ],
      ),
    );
  }
}
