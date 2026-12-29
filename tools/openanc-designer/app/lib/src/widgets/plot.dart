// SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
// SPDX-License-Identifier: Apache-2.0
import 'dart:math' as math;

import 'package:material_ui/material_ui.dart';

import '../theme.dart';

enum Stroke { solid, thick, dashed }

/// A curve over frequency, or with [low] and [high] the area between two.
class PlotLine {
  const PlotLine(this.x, this.y, {this.color = Tokens.accent, this.stroke = Stroke.solid}) : low = null, high = null;
  const PlotLine.area(this.x, this.low, this.high, {this.color = Tokens.accent}) : y = null, stroke = Stroke.solid;

  final List<double> x;
  final List<double>? y, low, high;
  final Color color;
  final Stroke stroke;
}

/// Curves over a logarithmic frequency axis.
class Plot extends StatelessWidget {
  const Plot({
    super.key,
    required this.curves,
    required this.low,
    required this.high,
    required this.step,
    this.from = 20,
    this.to = 20000,
    this.band,
    this.signed = true,
    this.decimals = 0,
    this.height = 180,
    this.label,
  });

  final List<PlotLine> curves;

  /// Vertical axis.
  final double low, high, step;

  /// Horizontal axis, Hz.
  final double from, to;

  /// Shaded range, Hz.
  final (double, double)? band;
  final bool signed;
  final int decimals;
  final double height;

  /// What it shows, for a screen reader.
  final String? label;

  @override
  Widget build(BuildContext context) => Semantics(
    label: label,
    image: true,
    child: SizedBox(
      height: height,
      width: double.infinity,
      child: CustomPaint(painter: _Painter(this, DefaultTextStyle.of(context).style)),
    ),
  );
}

class _Painter extends CustomPainter {
  _Painter(this.o, this.style);

  final Plot o;
  final TextStyle style;

  static const _ticks = {
    50: '50',
    100: '100',
    200: '200',
    500: '500',
    1000: '1k',
    2000: '2k',
    5000: '5k',
    10000: '10k',
    20000: '20k',
  };

  @override
  void paint(Canvas canvas, Size size) {
    const left = 36.0, right = 10.0, top = 6.0, bottom = 18.0;
    final area = Rect.fromLTRB(left, top, size.width - right, size.height - bottom);
    double x(double f) => area.left + area.width * math.log(f / o.from) / math.log(o.to / o.from);
    double y(double v) => area.top + area.height * (o.high - v) / (o.high - o.low); // curves are cut at the edges
    final grid = Paint()..color = Tokens.border;

    for (var v = o.low; v <= o.high + 1e-9; v += o.step) {
      canvas.drawLine(
        Offset(area.left, y(v)),
        Offset(area.right, y(v)),
        v.abs() < 1e-9 ? (Paint()..color = Tokens.muted) : grid,
      );
      final text = v.abs().toStringAsFixed(o.decimals);
      _text(
        canvas,
        '${v < -1e-9
            ? '−'
            : v > 1e-9 && o.signed
            ? '+'
            : ''}$text',
        Offset(area.left - 5, y(v)),
        1,
      );
    }
    _ticks.forEach((f, name) {
      if (f < o.from || f > o.to) return;
      canvas.drawLine(Offset(x(f.toDouble()), area.top), Offset(x(f.toDouble()), area.bottom), grid);
      _text(canvas, name, Offset(x(f.toDouble()), area.bottom + 10), 0.5);
    });
    if (o.band case (final lo, final hi)) {
      canvas.drawRect(
        Rect.fromLTRB(x(math.max(lo, o.from)), area.top, x(math.min(hi, o.to)), area.bottom),
        Paint()..color = Tokens.accent.withValues(alpha: 0.06),
      );
    }

    canvas.save();
    canvas.clipRect(area.inflate(1));
    for (final c in o.curves) {
      if (c.low != null) {
        final path = _line(c.x, c.high!, x, y);
        final back = [for (var i = c.x.length - 1; i >= 0; i--) i];
        for (final i in back) {
          if (c.low![i].isFinite) path.lineTo(x(c.x[i]), y(c.low![i]));
        }
        canvas.drawPath(path..close(), Paint()..color = c.color.withValues(alpha: 0.14));
      } else {
        final path = _line(c.x, c.y!, x, y);
        final paint = Paint()
          ..color = c.color
          ..style = PaintingStyle.stroke
          ..strokeJoin = StrokeJoin.round
          ..strokeWidth = c.stroke == Stroke.thick ? 2.4 : 1.6;
        canvas.drawPath(c.stroke == Stroke.dashed ? _dashed(path) : path, paint);
      }
    }
    canvas.restore();
  }

  static Path _line(List<double> f, List<double> v, double Function(double) x, double Function(double) y) {
    final path = Path();
    var pen = false;
    for (var i = 0; i < f.length; i++) {
      if (!v[i].isFinite) continue;
      pen ? path.lineTo(x(f[i]), y(v[i])) : path.moveTo(x(f[i]), y(v[i]));
      pen = true;
    }
    return path;
  }

  static Path _dashed(Path path) {
    final out = Path();
    for (final m in path.computeMetrics()) {
      for (var at = 0.0; at < m.length; at += 8) {
        out.addPath(m.extractPath(at, math.min(at + 5, m.length)), Offset.zero);
      }
    }
    return out;
  }

  /// [anchor]: 0 text starts at the point, 1 it ends there.
  void _text(Canvas canvas, String text, Offset at, double anchor) {
    final p = TextPainter(
      text: TextSpan(
        text: text,
        style: style.copyWith(fontSize: 9.5, height: 1, color: Tokens.textSecondary),
      ),
      textDirection: TextDirection.ltr,
    )..layout();
    p.paint(canvas, at - Offset(p.width * anchor, p.height / 2));
    p.dispose();
  }

  @override
  bool shouldRepaint(_Painter old) => old.o != o;
}

class LegendEntry {
  const LegendEntry(this.text, {this.color, this.stroke = Stroke.solid});

  final String text;

  /// Null: only text.
  final Color? color;
  final Stroke stroke;
}

class Legend extends StatelessWidget {
  const Legend(this.entries, {super.key});

  final List<LegendEntry> entries;

  @override
  Widget build(BuildContext context) => Padding(
    padding: const EdgeInsets.only(top: 6),
    child: Wrap(
      spacing: 14,
      runSpacing: 2,
      children: [
        for (final e in entries)
          Row(
            mainAxisSize: MainAxisSize.min,
            children: [
              if (e.color != null)
                Padding(
                  padding: const EdgeInsets.only(right: 5),
                  child: SizedBox(width: 16, height: 8, child: CustomPaint(painter: _Sample(e.color!, e.stroke))),
                ),
              Flexible(child: Text(e.text, style: Styles.hint)),
            ],
          ),
      ],
    ),
  );
}

class _Sample extends CustomPainter {
  _Sample(this.color, this.stroke);

  final Color color;
  final Stroke stroke;

  @override
  void paint(Canvas canvas, Size size) {
    final paint = Paint()
      ..color = color
      ..strokeWidth = stroke == Stroke.thick ? 3 : 2;
    final y = size.height / 2;
    if (stroke == Stroke.dashed) {
      canvas.drawLine(Offset(0, y), Offset(6, y), paint);
      canvas.drawLine(Offset(10, y), Offset(16, y), paint);
    } else {
      canvas.drawLine(Offset(0, y), Offset(size.width, y), paint);
    }
  }

  @override
  bool shouldRepaint(_Sample old) => old.color != color || old.stroke != stroke;
}
