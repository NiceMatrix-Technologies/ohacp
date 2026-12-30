// SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
// SPDX-License-Identifier: Apache-2.0
import 'package:material_ui/material_ui.dart';

import '../../i18n/strings.g.dart';
import '../project/project.dart';
import '../project/response.dart';
import '../theme.dart';
import '../widgets/basics.dart';
import '../widgets/plot.dart';
import 'measure_parts.dart';

enum Quantity { magnitude, phase, coherence }

/// The curves of one path, fitting by fitting, with what is to be said about them.
class MeasureChart extends StatefulWidget {
  const MeasureChart(this.project, this.path, {super.key, required this.name, required this.buttons});

  final Project project;
  final Path path;

  /// Of the path.
  final String name;
  final List<Widget> buttons;

  @override
  State<MeasureChart> createState() => _MeasureChartState();
}

class _MeasureChartState extends State<MeasureChart> {
  Quantity _chosen = Quantity.magnitude;

  Project get project => widget.project;
  Path get path => widget.path;

  /// Only levels are known at the ear simulator.
  bool get _ear => path == Path.passive || path == Path.open;
  Quantity get quantity => _ear ? Quantity.magnitude : _chosen;

  @override
  Widget build(BuildContext context) {
    final t = context.t;
    final curves = project.readable(path), leak = path == Path.secondary ? project.leak : null;
    final broken = [
      for (final e in project.measurements[path]!.entries)
        if (e.value == null) path.file(e.key),
    ];
    // The open ear to compare with, when the levels mean the same.
    final open = path == Path.passive ? project.readable(Path.open)[1] : null;
    final beside = curves.values.every((r) => r.unit == open?.unit) ? open : null;
    final (low, high, step) = switch (quantity) {
      Quantity.magnitude => _axis([
        for (final r in curves.values) ...r.magnitude,
        ...?beside?.magnitude,
      ], ear: _ear),
      Quantity.phase => (-180.0, 180.0, 90.0),
      Quantity.coherence => (0.0, 1.0, 0.25),
    };
    final title = _title(t, (curves.values.firstOrNull ?? beside)?.unit);
    return Panel(
      title: title,
      trailing: _ear ? null : _quantities(t),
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
                signed: quantity != Quantity.coherence && !_ear,
                decimals: quantity == Quantity.coherence ? 2 : 0,
                label: title,
                curves: [
                  if (beside != null)
                    PlotLine(beside.frequencies, beside.magnitude, color: Tokens.muted, stroke: Stroke.dashed),
                  for (final e in curves.entries)
                    if (e.key != leak?.fitting) PlotLine(e.value.frequencies, _values(e.value)),
                  if (curves[leak?.fitting] case final r?)
                    PlotLine(r.frequencies, _values(r), color: Tokens.warning, stroke: Stroke.dashed),
                ],
              ),
              if (curves.isEmpty && beside == null) Tag(t.measure.empty),
            ],
          ),
          Legend(_legend(t, curves.keys, leak, open: beside != null)),
          if (beside != null && curves.isNotEmpty) Text(t.measure.isolation, style: Styles.hint),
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
          Wrap(alignment: WrapAlignment.end, spacing: 8, runSpacing: 8, children: widget.buttons),
        ],
      ),
    );
  }

  String _title(Translations t, LevelUnit? unit) => t.measure.chart(
    path: widget.name,
    quantity: _ear
        ? t.measure.earLevel(
            unit: switch (unit) {
              LevelUnit.pascal => 'dB SPL',
              LevelUnit.fullScale => 'dBFS',
              _ => 'dB',
            },
          )
        : switch (quantity) {
            Quantity.magnitude => t.measure.magnitudeUnit,
            Quantity.phase => t.measure.phaseUnit,
            Quantity.coherence => t.measure.coherence,
          },
  );

  Widget _quantities(Translations t) => SizedBox(
    width: 230,
    child: Segments(
      options: {
        Quantity.magnitude: t.measure.magnitude,
        Quantity.phase: t.measure.phase,
        Quantity.coherence: t.measure.coherence,
      },
      selected: quantity,
      onSelected: (q) => setState(() => _chosen = q),
    ),
  );

  List<double> _values(Response r) => switch (quantity) {
    Quantity.magnitude => r.magnitude,
    Quantity.phase => r.phase,
    Quantity.coherence => r.coherence,
  };

  List<LegendEntry> _legend(Translations t, Iterable<int> fittings, Leak? leak, {required bool open}) => [
    if (path == Path.open && fittings.isNotEmpty)
      LegendEntry(t.measure.openCurve, color: Tokens.accent)
    else
      for (final (from, to) in _ranges([
        for (final k in fittings)
          if (k != leak?.fitting) k,
      ]))
        LegendEntry(
          from == to ? t.measure.fittingNumber(number: from) : t.measure.fittingRange(from: from, to: to),
          color: Tokens.accent,
        ),
    if (leak != null)
      LegendEntry(
        t.measure.fittingNumber(number: leak.fitting),
        color: Tokens.warning,
        stroke: Stroke.dashed,
      ),
    if (open) LegendEntry(t.measure.openCurve, color: Tokens.muted, stroke: Stroke.dashed),
  ];

  /// 1, 2, 3, 5 as 1–3 and 5.
  static List<(int, int)> _ranges(List<int> fittings) {
    final out = <(int, int)>[];
    for (final k in fittings) {
      out.isNotEmpty && out.last.$2 == k - 1 ? out.last = (out.last.$1, k) : out.add((k, k));
    }
    return out;
  }

  /// Whole steps of 10 dB around the values, 30 to 90 dB high.
  static (double, double, double) _axis(List<double> db, {required bool ear}) {
    if (db.isEmpty) return ear ? (30, 90, 10) : (-30, 20, 10);
    final top = db.reduce((a, b) => a > b ? a : b), bottom = db.reduce((a, b) => a < b ? a : b);
    final high = (top / 10).ceilToDouble() * 10;
    final low = (bottom / 10).floorToDouble() * 10;
    return (low.clamp(high - 90, high - 30), high, 10);
  }
}
