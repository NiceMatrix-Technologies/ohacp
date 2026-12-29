// SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
// SPDX-License-Identifier: Apache-2.0
import 'dart:math' as math;

import 'package:material_ui/material_ui.dart';

import '../../i18n/strings.g.dart';
import '../core/design_result.dart';
import '../format.dart';
import '../project/project.dart';
import '../theme.dart';
import '../widgets/basics.dart';
import '../widgets/plot.dart';
import 'band_dialog.dart';

/// Number of sections and band of a filter. A band of its own comes from a dialog.
class FilterChoices extends StatelessWidget {
  const FilterChoices({
    super.key,
    required this.project,
    required this.sectionsKey,
    required this.sections,
    required this.options,
    this.bandKey,
    this.band,
    this.bands = const [],
    this.bandLabel = '',
    this.bandTitle = '',
    this.disabled = const {},
    this.also,
  });

  final Project project;
  final String sectionsKey;
  final int sections;
  final Map<int, String> options;
  final String? bandKey;
  final (double, double)? band;
  final List<(double, double)> bands;
  final String bandLabel, bandTitle;
  final Set<int> disabled;

  /// Further keys that change with the number of sections.
  final Map<String, String> Function(int sections)? also;

  @override
  Widget build(BuildContext context) {
    final t = context.t;
    return Row(
      children: [
        Expanded(
          child: Labelled(
            t.design.sections,
            Segments(
              options: options,
              selected: options.containsKey(sections) ? sections : null,
              disabled: disabled,
              onSelected: (n) => project.change({sectionsKey: '$n', ...?also?.call(n)}).ignore(),
            ),
          ),
        ),
        const SizedBox(width: 14),
        Expanded(
          child: bandKey == null
              ? const SizedBox()
              : Labelled(
                  bandLabel,
                  Segments<(double, double)?>(
                    options: {for (final b in bands) b: frequencyBand(b), null: t.design.custom},
                    selected: bands.contains(band) ? band : null,
                    onSelected: (b) => b == null
                        ? _custom(context)
                        : project.change({bandKey!: '${plain(b.$1)} ${plain(b.$2)}'}).ignore(),
                  ),
                ),
        ),
      ],
    );
  }

  Future<void> _custom(BuildContext context) async {
    final s = project.settings;
    final chosen = await BandDialog.show(
      context,
      title: bandTitle,
      band: band!,
      outside: s.outsideGainDb,
      most: math.min(20000, s.rateHz * 0.45),
    );
    if (chosen == null) return;
    await project.change({
      bandKey!: '${plain(chosen.from)} ${plain(chosen.to)}',
      'outside_gain_db': plain(chosen.outside),
    });
  }
}

/// Target and fit of a filter. Whole tens around the target inside the band, at least 40 dB.
class FitPlot extends StatelessWidget {
  const FitPlot({
    super.key,
    required this.result,
    required this.fit,
    required this.band,
    required this.label,
    required this.sections,
  });

  final DesignResult? result;
  final Fit? fit;
  final (double, double)? band;
  final String label;
  final int sections;

  @override
  Widget build(BuildContext context) {
    final t = context.t, f = result?.frequencies ?? const <double>[];
    final (lo, hi) = band ?? (50.0, 10000.0);
    final inside = [
      for (var i = 0; i < f.length; i++)
        if (fit != null && f[i] >= lo && f[i] <= hi) fit!.target[i],
    ];
    final high = inside.isEmpty ? 20.0 : (inside.reduce(math.max) / 10).ceilToDouble() * 10 + 10;
    final low = inside.isEmpty ? -20.0 : (inside.reduce(math.min) / 10).floorToDouble() * 10 - 10;
    return Column(
      crossAxisAlignment: CrossAxisAlignment.stretch,
      children: [
        Plot(
          height: 165,
          low: math.min(low, high - 40),
          high: high,
          step: 10,
          band: band,
          label: label,
          curves: [
            if (fit case final fit?) ...[
              PlotLine(f, fit.target, color: Tokens.muted, stroke: Stroke.thick),
              PlotLine(f, fit.fit),
            ],
          ],
        ),
        Legend([
          LegendEntry(t.design.target, color: Tokens.muted, stroke: Stroke.thick),
          LegendEntry(t.design.fit(sections: sections), color: Tokens.accent),
        ]),
        const SizedBox(height: 10),
      ],
    );
  }
}
