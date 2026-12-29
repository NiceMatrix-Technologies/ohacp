// SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
// SPDX-License-Identifier: Apache-2.0
import 'dart:math' as math;

import 'package:material_ui/material_ui.dart';

import '../../i18n/strings.g.dart';
import '../format.dart';
import '../project/project.dart';
import '../theme.dart';
import '../widgets/basics.dart';
import '../widgets/plot.dart';
import 'filter_parts.dart';

class FeedforwardPanel extends StatelessWidget {
  const FeedforwardPanel(this.project, {super.key});

  final Project project;

  @override
  Widget build(BuildContext context) {
    final t = context.t, s = project.settings, r = project.result;
    return Panel(
      title: t.design.fitTitle,
      trailing: Text(t.design.bandHint, style: Styles.hint),
      child: Column(
        crossAxisAlignment: CrossAxisAlignment.stretch,
        children: [
          FitPlot(result: r, fit: r?.feedforward, band: s.ffBand, label: t.design.fitTitle, sections: s.ffSections),
          FilterChoices(
            project: project,
            sectionsKey: 'ff_sections',
            sections: s.ffSections,
            options: const {2: '2', 4: '4', 6: '6'},
            bandKey: 'ff_band_hz',
            band: s.ffBand,
            bands: const [(50, 1000), (80, 2000)],
            bandLabel: t.design.band,
            bandTitle: t.bandDialog.feedforward,
          ),
          const SizedBox(height: 6),
          Fact(t.design.outside, '+${plain(s.outsideGainDb)} dB'),
        ],
      ),
    );
  }
}

class FeedbackPanel extends StatelessWidget {
  const FeedbackPanel(this.project, {super.key});

  final Project project;

  @override
  Widget build(BuildContext context) {
    final t = context.t, s = project.settings, r = project.result;
    final loops = r?.loops ?? const <List<double>>[], f = r?.frequencies ?? const <double>[];
    List<double> over(double Function(Iterable<double>) of) => [
      for (var i = 0; i < f.length; i++) of([for (final l in loops) l[i]]),
    ];
    return Panel(
      title: t.design.loopTitle,
      trailing: Text(t.design.loopBandHint, style: Styles.hint),
      child: Column(
        crossAxisAlignment: CrossAxisAlignment.stretch,
        children: [
          Plot(
            height: 165,
            low: -30,
            high: 20,
            step: 10,
            band: s.fbBand,
            label: t.design.loopTitle,
            curves: [
              if (loops.isNotEmpty) ...[
                PlotLine.area(f, over((v) => v.reduce(math.min)), over((v) => v.reduce(math.max))),
                PlotLine(f, over((v) => v.reduce((a, b) => a + b) / v.length), stroke: Stroke.thick),
              ],
            ],
          ),
          Legend([
            LegendEntry(t.design.mean, color: Tokens.accent, stroke: Stroke.thick),
            if (loops.isNotEmpty) LegendEntry(t.design.range(count: loops.length)),
          ]),
          const SizedBox(height: 10),
          FilterChoices(
            project: project,
            sectionsKey: 'fb_sections',
            sections: s.fbSections,
            options: {0: t.design.off, 2: '2', 4: '4', 6: '6'},
            also: (n) => n == 0 ? {'music_sections': '0'} : {}, // it only serves the feedback
            bandKey: 'fb_band_hz',
            band: s.fbBand,
            bands: const [(50, 500), (80, 800)],
            bandLabel: t.design.loopBand,
            bandTitle: t.bandDialog.feedback,
          ),
          const SizedBox(height: 8),
          Text(t.design.loopHint, style: Styles.hint),
        ],
      ),
    );
  }
}

class MusicPanel extends StatelessWidget {
  const MusicPanel(this.project, {super.key});

  final Project project;

  @override
  Widget build(BuildContext context) {
    final t = context.t, s = project.settings, r = project.result;
    return Panel(
      title: t.design.musicTitle,
      child: Column(
        crossAxisAlignment: CrossAxisAlignment.stretch,
        children: [
          FitPlot(result: r, fit: r?.music, band: null, label: t.design.musicTitle, sections: s.musicSections),
          FilterChoices(
            project: project,
            sectionsKey: 'music_sections',
            sections: s.musicSections,
            options: {0: t.design.off, 2: '2', 3: '3', 4: '4', 6: '6'},
            disabled: s.fbSections > 0 ? const {} : const {2, 3, 4, 6},
          ),
          const SizedBox(height: 8),
          Text(t.design.musicHint, style: Styles.hint),
        ],
      ),
    );
  }
}
