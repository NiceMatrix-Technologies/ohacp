// SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
// SPDX-License-Identifier: Apache-2.0
import 'dart:math' as math;

import 'package:material_ui/material_ui.dart';

import '../../i18n/strings.g.dart';
import '../core/design_result.dart';
import '../theme.dart';
import '../widgets/basics.dart';
import '../widgets/plot.dart';

/// Predicted change at the inner microphone of the first level.
class PredictionPanel extends StatelessWidget {
  const PredictionPanel({super.key, required this.result, required this.running});

  final DesignResult? result;
  final bool running;

  @override
  Widget build(BuildContext context) {
    final t = context.t, r = result, level = r?.levels.first;
    final curves = <PlotLine>[];
    if (level != null) {
      final f = r!.frequencies, n = f.length;
      double at(int i, double Function(double, double) pick) => level.total.map((l) => l[i]).reduce(pick);
      curves.addAll([
        PlotLine.area(f, [for (var i = 0; i < n; i++) at(i, math.min)], [for (var i = 0; i < n; i++) at(i, math.max)]),
        if (level.feedforward case final ff? when level.feedback != null)
          PlotLine(f, ff, color: Tokens.muted, stroke: Stroke.dashed),
        if (level.feedback case final fb? when level.feedforward != null)
          PlotLine(f, fb, color: Tokens.warning, stroke: Stroke.dashed),
        PlotLine(f, [for (var i = 0; i < n; i++) at(i, (a, b) => a + b) / level.total.length], stroke: Stroke.thick),
      ]);
    }
    return Panel(
      title: t.design.predicted,
      subtitle: t.design.atInnerMic,
      trailing: Tag(t.design.prediction),
      child: Column(
        crossAxisAlignment: CrossAxisAlignment.stretch,
        children: [
          Stack(
            alignment: Alignment.center,
            children: [
              Opacity(
                opacity: running ? 0.4 : 1,
                child: Plot(
                  height: 180,
                  low: -40,
                  high: 15,
                  step: 5,
                  to: 10000,
                  curves: curves,
                  label: '${t.design.predicted} ${t.design.atInnerMic}',
                ),
              ),
              if (running)
                Row(
                  mainAxisSize: MainAxisSize.min,
                  children: [
                    const SizedBox.square(dimension: 16, child: CircularProgressIndicator(strokeWidth: 2)),
                    const SizedBox(width: 8),
                    Text(t.design.running, style: Styles.body),
                  ],
                ),
            ],
          ),
          Legend([
            LegendEntry(t.design.total, color: Tokens.accent, stroke: Stroke.thick),
            if (level?.feedforward != null && level?.feedback != null) ...[
              LegendEntry(t.design.feedforward, color: Tokens.muted, stroke: Stroke.dashed),
              LegendEntry(t.design.feedback, color: Tokens.warning, stroke: Stroke.dashed),
            ],
            if (r != null) LegendEntry(t.design.range(count: r.fittings)),
          ]),
        ],
      ),
    );
  }
}
