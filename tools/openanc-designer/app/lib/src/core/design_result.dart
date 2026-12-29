// SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
// SPDX-License-Identifier: Apache-2.0

/// What oad_app_design() returns.
class DesignResult {
  DesignResult(Map<String, dynamic> j)
    : design = (j['design'] as num?)?.toInt(),
      fittings = (j['fittings'] as num).toInt(),
      frequencies = _list(j['freq_hz'])!,
      feedforward = Fit.of(j['ff']),
      music = Fit.of(j['music']),
      loops = _lists((j['fb'] as Map?)?['loop']),
      levels = [for (final l in j['levels'] as List) LevelResult(l as Map<String, dynamic>)],
      transparency = j['transparency'] == null ? null : TransparencyResult(j['transparency'] as Map<String, dynamic>),
      macPerSecond = _number(j['mac_per_s'])!;

  /// The version it was saved as, null for a preview.
  final int? design;
  final int fittings;
  final List<double> frequencies;
  final Fit? feedforward, music;

  /// Feedback loop gain per fitting, dB; empty without feedback.
  final List<List<double>> loops;
  final List<LevelResult> levels;
  final TransparencyResult? transparency;
  final double macPerSecond;
}

class Fit {
  Fit(this.target, this.fit, this.error);

  static Fit? of(Object? j) => j is Map ? Fit(_list(j['target'])!, _list(j['fit'])!, _number(j['error']) ?? 0) : null;

  final List<double> target, fit;
  final double error;
}

class LevelResult {
  LevelResult(Map<String, dynamic> j)
    : total = _lists(j['total']),
      feedforward = _list(j['ff']),
      feedback = _list(j['fb']),
      phaseMargin = _number(j['phase_margin_deg']),
      gainMargin = _number(j['gain_margin_db']),
      deviation = _number(j['deviation_db'])!,
      sections = [for (final n in j['sections'] as List) (n as num).toInt()];

  /// Predicted change at the inner microphone per fitting, dB.
  final List<List<double>> total;

  /// Of the mean path, with only one of the two filters; null when it is not used.
  final List<double>? feedforward, feedback;

  /// Of the worst fitting; null without feedback.
  final double? phaseMargin, gainMargin;
  final double deviation;

  /// Feedforward, feedback, music.
  final List<int> sections;
}

class TransparencyResult {
  TransparencyResult(Map<String, dynamic> j)
    : target = _lists(j['target']),
      total = _lists(j['total']),
      errorDb = _number(j['error_db'])!;

  final List<List<double>> target, total;
  final double errorDb;
}

double? _number(Object? v) => (v as num?)?.toDouble();
List<double>? _list(Object? v) => v == null ? null : [for (final x in v as List) (x as num?)?.toDouble() ?? double.nan];
List<List<double>> _lists(Object? v) => v == null ? const [] : [for (final l in v as List) _list(l)!];
