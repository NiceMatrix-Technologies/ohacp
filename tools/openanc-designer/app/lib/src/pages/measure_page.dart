// SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
// SPDX-License-Identifier: Apache-2.0
import 'package:material_ui/material_ui.dart';

import '../../i18n/strings.g.dart';
import '../device/device.dart';
import '../device/fitting_run.dart';
import '../project/project.dart';
import '../project/response.dart';
import '../theme.dart';
import '../widgets/basics.dart';
import '../widgets/plot.dart';
import 'measure_dialog.dart';
import 'measure_parts.dart';

enum Quantity { magnitude, phase, coherence }

/// Step 2: what has been measured, fitting by fitting.
class MeasurePage extends StatefulWidget {
  const MeasurePage(this.project, this.device, {super.key});

  final Project project;
  final Device device;

  @override
  State<MeasurePage> createState() => _MeasurePageState();
}

class _MeasurePageState extends State<MeasurePage> {
  Path path = Path.secondary;
  Quantity quantity = Quantity.magnitude;

  Project get project => widget.project;

  @override
  Widget build(BuildContext context) {
    final t = context.t;
    return PageFrame(
      title: t.step.measure,
      trailing: DeviceLine(widget.project, widget.device),
      sideLeft: true,
      left: [_settings(t), _items(t)],
      right: [_chart(t)],
    );
  }

  void _measure(int fitting) => MeasureDialog.show(context, project, widget.device, fitting);

  Widget _settings(Translations t) => Panel(
    title: t.measure.settings,
    child: Column(
      crossAxisAlignment: CrossAxisAlignment.stretch,
      children: [
        Fact(t.measure.ear, t.measure.none),
        Fact(t.measure.soundCard, t.measure.none),
        Fact(t.measure.calibration, t.measure.none),
        const SizedBox(height: 6),
        Labelled(
          t.measure.source,
          Segments(
            options: {0: t.measure.sourceChannel, 1: t.measure.sourceVendor, 2: t.measure.sourceFile},
            selected: 0,
            onSelected: (_) {},
            disabled: const {1, 2},
          ),
        ),
        const SizedBox(height: 8),
        Labelled(t.measure.stimulus, Text(t.measure.sweep(repeats: FittingRun.repeats), style: Styles.body)),
      ],
    ),
  );

  Widget _items(Translations t) => Panel(
    title: t.measure.items,
    trailing: Text(t.measure.wanted(count: Project.wanted), style: Styles.hint),
    child: Column(
      children: [
        for (final p in Path.values)
          ItemRow(
            name: _name(t, p),
            hint: switch (p) {
              Path.secondary => t.measure.secondaryHint,
              Path.primary => t.measure.primaryHint,
              Path.passive => t.measure.passiveHint,
              Path.open => t.measure.openHint,
            },
            dots: _dots(p),
            tag: _tag(t, p),
            selected: p == path,
            onTap: () => setState(() => path = p),
          ),
      ],
    ),
  );

  static String _name(Translations t, Path p) => switch (p) {
    Path.secondary => t.measure.secondary,
    Path.primary => t.measure.primary,
    Path.passive => t.measure.passive,
    Path.open => t.measure.open,
  };

  int _count(Path p) => p.once ? 1 : Project.wanted;

  /// Fittings to look at again: unreadable files, and the one that leaks.
  Set<int> _doubtful(Path p) => {
    for (final e in project.measurements[p]!.entries)
      if (e.value == null) e.key,
    if (p == Path.secondary) ?project.leak?.fitting,
  };

  List<Color> _dots(Path p) {
    final there = project.measurements[p]!, doubtful = _doubtful(p);
    final n = [_count(p), ...there.keys].reduce((a, b) => a > b ? a : b);
    return [
      for (var k = 1; k <= n; k++)
        doubtful.contains(k)
            ? Tokens.warning
            : there.containsKey(k)
            ? Tokens.text
            : Tokens.border,
    ];
  }

  Widget _tag(Translations t, Path p) {
    final doubtful = _doubtful(p).length, missing = _count(p) - project.measurements[p]!.length;
    if (doubtful > 0) return Tag(t.measure.again(count: doubtful), tone: Tone.warning);
    if (missing <= 0) return Tag(t.measure.complete, tone: Tone.good);
    return Tag(p.once ? t.measure.once : t.measure.missing(count: missing));
  }

  Widget _chart(Translations t) {
    final curves = project.readable(path), leak = path == Path.secondary ? project.leak : null;
    final broken = [
      for (final e in project.measurements[path]!.entries)
        if (e.value == null) path.file(e.key),
    ];
    final (low, high, step) = switch (quantity) {
      Quantity.magnitude => _axis([for (final r in curves.values) ...r.magnitude]),
      Quantity.phase => (-180.0, 180.0, 90.0),
      Quantity.coherence => (0.0, 1.0, 0.25),
    };
    final title = t.measure.chart(
      path: _name(t, path),
      quantity: switch (quantity) {
        Quantity.magnitude => t.measure.magnitudeUnit,
        Quantity.phase => t.measure.phaseUnit,
        Quantity.coherence => t.measure.coherence,
      },
    );
    List<double> values(Response r) => switch (quantity) {
      Quantity.magnitude => r.magnitude,
      Quantity.phase => r.phase,
      Quantity.coherence => r.coherence,
    };
    return Panel(
      title: title,
      trailing: SizedBox(
        width: 230,
        child: Segments(
          options: {
            Quantity.magnitude: t.measure.magnitude,
            Quantity.phase: t.measure.phase,
            Quantity.coherence: t.measure.coherence,
          },
          selected: quantity,
          onSelected: (q) => setState(() => quantity = q),
        ),
      ),
      child: Column(
        crossAxisAlignment: CrossAxisAlignment.stretch,
        children: [
          Stack(
            alignment: Alignment.center,
            children: [
              Plot(
                height: 380,
                low: low,
                high: high,
                step: step,
                signed: quantity != Quantity.coherence,
                decimals: quantity == Quantity.coherence ? 2 : 0,
                label: title,
                curves: [
                  for (final e in curves.entries)
                    if (e.key != leak?.fitting) PlotLine(e.value.frequencies, values(e.value)),
                  if (curves[leak?.fitting] case final r?)
                    PlotLine(r.frequencies, values(r), color: Tokens.warning, stroke: Stroke.dashed),
                ],
              ),
              if (curves.isEmpty) Tag(t.measure.empty),
            ],
          ),
          Legend([
            for (final range in _ranges([
              for (final k in curves.keys)
                if (k != leak?.fitting) k,
            ]))
              LegendEntry(
                range.$1 == range.$2
                    ? t.measure.fittingNumber(number: range.$1)
                    : t.measure.fittingRange(from: range.$1, to: range.$2),
                color: Tokens.accent,
              ),
            if (leak != null)
              LegendEntry(
                t.measure.fittingNumber(number: leak.fitting),
                color: Tokens.warning,
                stroke: Stroke.dashed,
              ),
          ]),
          for (final f in broken) Notice(t.measure.damaged(file: f)),
          if (leak != null)
            Notice(
              t.measure.leak(
                number: leak.fitting,
                drop: leak.dropDb.round(),
                coherence: leak.coherence.toStringAsFixed(2),
              ),
            ),
          const SizedBox(height: 14),
          Wrap(
            alignment: WrapAlignment.end,
            spacing: 8,
            runSpacing: 8,
            children: [
              if (leak != null) ...[
                Button(t.measure.keep, onPressed: () => project.keepLeak(leak.fitting)),
                Button(t.measure.repeat(number: leak.fitting), onPressed: () => _measure(leak.fitting)),
              ],
              Button(
                t.measure.start(number: project.nextFitting),
                primary: true,
                onPressed: () => _measure(project.nextFitting),
              ),
            ],
          ),
        ],
      ),
    );
  }

  /// 1, 2, 3, 5 as 1–3 and 5.
  static List<(int, int)> _ranges(List<int> fittings) {
    final out = <(int, int)>[];
    for (final k in fittings) {
      out.isNotEmpty && out.last.$2 == k - 1 ? out.last = (out.last.$1, k) : out.add((k, k));
    }
    return out;
  }

  /// Whole steps of 10 dB around the values, 30 to 90 dB high.
  static (double, double, double) _axis(List<double> db) {
    if (db.isEmpty) return (-30, 20, 10);
    final top = db.reduce((a, b) => a > b ? a : b), bottom = db.reduce((a, b) => a < b ? a : b);
    final high = (top / 10).ceilToDouble() * 10;
    final low = (bottom / 10).floorToDouble() * 10;
    return (low.clamp(high - 90, high - 30), high, 10);
  }
}
