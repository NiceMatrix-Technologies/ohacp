// SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
// SPDX-License-Identifier: Apache-2.0
import 'dart:math' as math;

import 'package:material_ui/material_ui.dart';

import '../../i18n/strings.g.dart';
import '../project/project.dart';
import '../theme.dart';
import '../widgets/basics.dart';
import '../widgets/plot.dart';
import 'filter_parts.dart';

class TransparencyPanel extends StatelessWidget {
  const TransparencyPanel(this.project, {super.key, required this.onMeasure});

  final Project project;
  final VoidCallback onMeasure;

  @override
  Widget build(BuildContext context) {
    final t = context.t, s = project.settings, r = project.result;
    if (!project.canDesignTransparency) {
      return Panel(
        title: t.design.needTitle,
        child: Column(
          crossAxisAlignment: CrossAxisAlignment.stretch,
          children: [
            Text(t.design.needHint, style: Styles.hint),
            const SizedBox(height: 8),
            Align(
              alignment: Alignment.centerRight,
              child: Button(t.design.goMeasure, onPressed: onMeasure),
            ),
            if (s.transparencySections > 0) _choices(t), // to do without it
          ],
        ),
      );
    }
    final f = r?.frequencies ?? const <double>[], result = r?.transparency;
    List<double> mean(List<List<double>> all) => [
      for (var i = 0; i < f.length; i++) all.map((l) => l[i]).reduce((a, b) => a + b) / all.length,
    ];
    final target = result == null ? const <double>[] : mean(result.target);
    final most = [
      25.0,
      for (var i = 0; i < target.length; i++)
        if (f[i] >= s.transparencyBand.$1 && f[i] <= s.transparencyBand.$2) target[i],
    ].reduce(math.max);
    final high = (most / 10).ceilToDouble() * 10;
    return Panel(
      title: t.design.transparencyTitle,
      trailing: Text(t.design.transparencyBandHint, style: Styles.hint),
      child: Column(
        crossAxisAlignment: CrossAxisAlignment.stretch,
        children: [
          Plot(
            height: 300,
            low: -10,
            high: high,
            step: high > 30 ? 10 : 5,
            band: s.transparencyBand,
            label: t.design.transparencyTitle,
            curves: [
              if (result != null) ...[
                PlotLine(f, target, color: Tokens.muted, stroke: Stroke.thick),
                PlotLine(f, mean(result.total)),
              ],
            ],
          ),
          Legend([
            LegendEntry(t.design.transparencyTarget, color: Tokens.muted, stroke: Stroke.thick),
            LegendEntry(t.design.transparencyResult, color: Tokens.accent),
          ]),
          const SizedBox(height: 10),
          _choices(t),
        ],
      ),
    );
  }

  Widget _choices(Translations t) {
    final s = project.settings;
    return FilterChoices(
      project: project,
      sectionsKey: 'transparency_sections',
      sections: s.transparencySections,
      options: {0: t.design.transparencyOff, 4: '4', 5: '5', 6: '6'},
      bandKey: 'transparency_band_hz',
      band: s.transparencyBand,
      bands: const [(100, 6000)],
      bandLabel: t.design.transparencyBand,
      bandTitle: t.bandDialog.transparency,
    );
  }
}
