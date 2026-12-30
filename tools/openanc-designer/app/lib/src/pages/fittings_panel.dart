// SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
// SPDX-License-Identifier: Apache-2.0
import 'package:material_ui/material_ui.dart';

import '../../i18n/strings.g.dart';
import '../format.dart';
import '../project/project.dart';
import '../project/settings.dart';
import '../project/verification.dart';
import '../theme.dart';
import '../widgets/basics.dart';

/// The measured fittings of a design, one per line, against what has to be reached.
class FittingsPanel extends StatelessWidget {
  const FittingsPanel(this.settings, this.checks, {super.key, required this.onMeasure});

  final ProjectSettings settings;
  final List<FittingCheck> checks;

  /// Measures a fitting; null without a design.
  final ValueChanged<int>? onMeasure;

  @override
  Widget build(BuildContext context) {
    final t = context.t, s = settings, ear = checks.any((c) => c.ear != null);
    final next = [for (var k = 1; k <= Project.most; k++) k]
        .where((k) => !checks.any((c) => c.fitting == k && c.noiseDba != null))
        .firstOrNull;
    final criteria = t.verify.criteria(
      reduction: plain(s.passReductionDb),
      boost: plain(s.passBoostDb),
      noise: plain(s.passNoiseDba),
    );
    return Panel(
      title: t.verify.perFitting,
      trailing: Button(
        t.verify.measureFitting(number: next ?? Project.most),
        primary: true,
        small: true,
        onPressed: onMeasure == null || next == null ? null : () => onMeasure!(next),
      ),
      child: Column(
        crossAxisAlignment: CrossAxisAlignment.stretch,
        children: [
          Table(
            defaultVerticalAlignment: TableCellVerticalAlignment.middle,
            columnWidths: {
              for (final (i, w) in [
                1.0,
                if (ear) ...[1.3, 1.3, 1.5, 1.1, 1.15] else ...[1.6, 1.6, 1.2, 0.9],
              ].indexed)
                i: FlexColumnWidth(w),
            },
            border: const TableBorder(
              horizontalInside: BorderSide(color: Tokens.border),
              bottom: BorderSide(color: Tokens.border),
            ),
            children: [
              TableRow(
                children: [
                  for (final h in [
                    t.measure.fitting,
                    t.verify.mean,
                    if (ear) t.verify.earMean,
                    t.verify.boost,
                    t.verify.noise,
                    t.verify.result,
                  ])
                    _cell(h, style: Styles.label),
                ],
              ),
              for (final c in checks) _row(t, c, ear: ear),
            ],
          ),
          const SizedBox(height: 8),
          Text(ear ? '$criteria${t.verify.criteriaEar}' : criteria, style: Styles.hint),
        ],
      ),
    );
  }

  static Widget _cell(String text, {TextStyle? style}) => Padding(
    padding: const EdgeInsets.symmetric(horizontal: 6, vertical: 6),
    child: Text(text, style: style ?? Styles.body.copyWith(fontSize: 12)),
  );

  TableRow _row(Translations t, FittingCheck c, {required bool ear}) => TableRow(
    children: [
      _cell('${c.fitting}'),
      _cell('${tenths(c.meanDb)} dB'),
      if (ear) _cell(c.ear == null ? '–' : '${tenths(c.ear!.meanDb)} dB'),
      _cell(t.verify.boostValue(db: tenths(c.boostDb), frequency: frequency(c.boostHz))),
      _cell(c.noiseDba == null ? '–' : '${c.noiseDba! < 0 ? '' : '+'}${tenths(c.noiseDba!)} dB(A)'),
      Padding(
        padding: const EdgeInsets.all(5),
        child: Align(
          alignment: Alignment.centerLeft,
          child: switch (c.passes(settings)) {
            true => Tag(t.verify.pass, tone: Tone.good),
            false => Tag(t.verify.fail, tone: Tone.bad),
            null => Tag(t.verify.pending),
          },
        ),
      ),
    ],
  );
}
