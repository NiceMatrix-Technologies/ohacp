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
import 'failure_panel.dart';
import 'filter_panels.dart';
import 'level_dialog.dart';
import 'prediction_panel.dart';
import 'transparency_panel.dart';

enum _Filter { feedforward, feedback, music, transparency }

/// Step 3: filters from the measurements, and what they are predicted to do.
class DesignPage extends StatefulWidget {
  const DesignPage(this.project, {super.key, required this.onNext, required this.onMeasure, this.banner});

  final Project project;
  final VoidCallback onNext, onMeasure;
  final Widget? banner;

  @override
  State<DesignPage> createState() => _DesignPageState();
}

class _DesignPageState extends State<DesignPage> {
  _Filter filter = _Filter.feedforward;

  Project get project => widget.project;

  @override
  Widget build(BuildContext context) {
    final t = context.t, s = project.settings, r = project.result;
    return PageFrame(
      title: t.step.design,
      trailing: _tabs(t),
      banner: widget.banner,
      left: [
        switch (filter) {
          _Filter.feedforward => FeedforwardPanel(project),
          _Filter.feedback => FeedbackPanel(project),
          _Filter.music => MusicPanel(project),
          _Filter.transparency => TransparencyPanel(project, onMeasure: widget.onMeasure),
        },
        if (filter != _Filter.transparency) PredictionPanel(result: r, running: project.designing),
      ],
      right: [
        if (project.failure case final f?) FailurePanel(f),
        if (filter == _Filter.transparency && r?.transparency != null) _difference(t, r!.transparency!),
        if (r != null) _stability(t, r),
        _levels(t),
        if (r != null) _output(t, r),
      ],
      actions: [
        Button(t.design.save, onPressed: r == null || project.designing ? null : () => _save(context)),
        Button(t.design.next, primary: true, onPressed: project.designs.isEmpty ? null : widget.onNext),
      ],
      side: 330,
      key: ValueKey(s.id),
    );
  }

  Future<void> _save(BuildContext context) async {
    final messenger = ScaffoldMessenger.of(context), t = context.t;
    final number = await project.save();
    if (number != null) messenger.showSnackBar(SnackBar(content: Text(t.design.saved(number: number))));
  }

  Widget _tabs(Translations t) => Row(
    mainAxisSize: MainAxisSize.min,
    children: [
      for (final f in _Filter.values)
        InkWell(
          onTap: () => setState(() => filter = f),
          child: Container(
            padding: const EdgeInsets.symmetric(horizontal: 12, vertical: 7),
            decoration: BoxDecoration(
              border: Border(
                bottom: BorderSide(color: f == filter ? Tokens.accent : Tokens.border, width: f == filter ? 2 : 1),
              ),
            ),
            child: Text(
              switch (f) {
                _Filter.feedforward => t.design.feedforward,
                _Filter.feedback => t.design.feedback,
                _Filter.music => t.design.music,
                _Filter.transparency => t.design.transparency,
              },
              style: TextStyle(
                fontSize: 13,
                fontWeight: f == filter ? FontWeight.w600 : FontWeight.w400,
                color: f == filter ? Tokens.accent : Tokens.textSecondary,
              ),
            ),
          ),
        ),
    ],
  );

  Widget _stability(Translations t, DesignResult r) {
    final s = project.settings;
    final worst = r.levels.where((l) => l.phaseMargin != null).toList()
      ..sort((a, b) => a.phaseMargin!.compareTo(b.phaseMargin!));
    final deviation = r.levels.map((l) => l.deviation).reduce(math.max);
    return Panel(
      title: t.design.stability,
      trailing: Tag(t.design.pass, tone: Tone.good),
      child: Column(
        crossAxisAlignment: CrossAxisAlignment.stretch,
        children: [
          if (worst.isEmpty)
            Text(t.design.noFeedback, style: Styles.hint)
          else
            Row(
              children: [
                Expanded(
                  child: _Big(
                    '${worst.first.phaseMargin!.floor()}°',
                    t.design.phaseMargin(value: plain(s.phaseMargin)),
                  ),
                ),
                Expanded(
                  child: _Big(
                    tenths(worst.map((l) => l.gainMargin!).reduce(math.min)),
                    t.design.gainMargin(value: plain(s.gainMargin)),
                  ),
                ),
              ],
            ),
          const SizedBox(height: 6),
          Fact(t.design.allFittings(count: r.fittings), t.design.allStable),
          Fact(t.design.quantized, t.design.deviation(value: plain((deviation * 100).ceil() / 100))),
          Fact(t.design.poles, t.design.allStable),
        ],
      ),
    );
  }

  Widget _difference(Translations t, TransparencyResult r) => Panel(
    title: t.design.difference,
    trailing: Tag('${tenths(r.errorDb)} dB', tone: Tone.good),
    child: Text(t.design.differenceHint, style: Styles.hint),
  );

  Future<void> _editLevels() async {
    final s = project.settings;
    final levels = await LevelDialog.show(context, s.levels, feedback: s.fbSections > 0);
    if (levels != null) await project.setLevels(levels);
  }

  Widget _levels(Translations t) {
    final s = project.settings;
    String percent(double v) => '${(v * 100).round()}';
    return Panel(
      title: t.design.levels,
      subtitle: t.design.levelsHint,
      trailing: Button(t.design.edit, small: true, onPressed: _editLevels),
      child: Column(
        children: [
          for (final l in s.levels)
            Fact(
              levelName(t, l.name),
              s.fbSections > 0
                  ? t.design.levelBoth(ff: percent(l.ff), fb: percent(l.fb))
                  : t.design.levelFeedforward(ff: percent(l.ff)),
            ),
          if (s.transparencySections > 0) Fact(t.design.transparency, t.design.levelTransparency),
        ],
      ),
    );
  }

  Widget _output(Translations t, DesignResult r) {
    final n = r.levels.first.sections;
    return Panel(
      title: t.design.output,
      child: Column(
        crossAxisAlignment: CrossAxisAlignment.stretch,
        children: [
          Fact(t.design.limit, '${plain(project.settings.outLimitDbfs)} dBFS'),
          Fact(t.design.filters, t.design.filterCount(ff: n[0], fb: n[1], music: n[2])),
          Fact(t.design.load, t.design.loadValue(value: _load(t, r.macPerSecond))),
          Text(t.design.loadHint, style: Styles.hint),
        ],
      ),
    );
  }

  /// Chinese counts in ten thousands, English in millions.
  static String _load(Translations t, double macs) =>
      t.$meta.locale.languageCode == 'zh' ? '${(macs / 1e4).round()}' : plain(macs / 1e6, 1);
}

class _Big extends StatelessWidget {
  const _Big(this.value, this.text);

  final String value, text;

  @override
  Widget build(BuildContext context) => Row(
    children: [
      Text(value, style: const TextStyle(fontSize: 25, fontWeight: FontWeight.w700, height: 1.2)),
      const SizedBox(width: 6),
      Flexible(child: Text(text, style: Styles.hint.copyWith(height: 1.35))),
    ],
  );
}
