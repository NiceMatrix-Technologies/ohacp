// SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
// SPDX-License-Identifier: Apache-2.0
import 'package:material_ui/material_ui.dart';

import '../../i18n/strings.g.dart';
import '../core/oad.dart';
import '../format.dart';
import '../project/project.dart';
import '../system.dart';
import '../theme.dart';
import '../widgets/basics.dart';
import '../widgets/fields.dart';

/// Step 1: what the earphone is, and what a design has to reach. Every field is saved when it is left.
class ModelPage extends StatelessWidget {
  const ModelPage(this.project, {super.key, required this.onNext});

  final Project project;
  final VoidCallback onNext;

  static const _rates = [48000.0, 96000.0, 192000.0, 384000.0];

  @override
  Widget build(BuildContext context) {
    final t = context.t;
    return PageFrame(
      title: t.step.model,
      side: 340,
      left: [_earphone(t), _pass(t), _safety(t)],
      right: [_key(context, t), _folder(t)],
      actions: [Button(t.design.next, primary: true, onPressed: onNext)],
    );
  }

  void _words(String key, String value) => project.change({key: value}, redesign: false).ignore();
  void _number(String key, double? value, {bool redesign = false}) =>
      project.change({key: '$value'}, redesign: redesign).ignore();

  Widget _row(List<Widget> children) => Padding(
    padding: const EdgeInsets.only(bottom: 10),
    child: Row(
      crossAxisAlignment: CrossAxisAlignment.end, // labels may take two lines
      children: [
        for (final (i, c) in children.indexed) ...[if (i > 0) const SizedBox(width: 14), Expanded(child: c)],
      ],
    ),
  );

  Widget _earphone(Translations t) {
    final s = project.settings;
    return Panel(
      title: t.model.earphone,
      child: Column(
        children: [
          _row([
            TextEntry(label: t.model.name, value: s.name, required: true, onSaved: (v) => _words('name', v)),
            Labelled(
              t.model.side,
              Segments(
                options: {'left': t.app.left, 'right': t.app.right},
                selected: s.side,
                onSelected: (v) => _words('side', v),
              ),
            ),
          ]),
          _row([
            TextEntry(label: t.model.chip, value: s.chip, hint: t.model.optional, onSaved: (v) => _words('chip', v)),
            Choice<double>(
              label: t.model.rate,
              options: {
                for (final r in {..._rates, s.rateHz}) r: '${plain(r / 1000, 1)} kHz',
              },
              value: s.rateHz,
              onSelected: (v) => project.change({'rate_hz': plain(v)}).ignore(),
            ),
          ]),
          TextEntry(
            label: t.model.mics,
            value: s.mics,
            hint: t.model.optional,
            maxBytes: 127,
            onSaved: (v) => _words('mics', v),
          ),
        ],
      ),
    );
  }

  Widget _limit(
    Translations t,
    String label,
    String key,
    double value,
    double low,
    double high,
    String unit, {
    bool redesign = false,
  }) => NumberEntry(
    label: label,
    value: value,
    low: low,
    high: high,
    unit: unit,
    rangeText: t.model.range(from: plain(low), to: plain(high)),
    onSaved: (v) => _number(key, v, redesign: redesign),
  );

  Widget _pass(Translations t) {
    final s = project.settings;
    return Panel(
      title: t.model.pass,
      trailing: Text(t.model.passHint, style: Styles.hint),
      child: _row([
        _limit(t, t.model.reduction, 'pass_reduction_db', s.passReductionDb, 0, 60, 'dB'),
        _limit(t, t.model.boost, 'pass_boost_db', s.passBoostDb, 0, 20, 'dB'),
        _limit(t, t.model.noise, 'pass_noise_dba', s.passNoiseDba, 0, 20, 'dB(A)'),
      ]),
    );
  }

  Widget _safety(Translations t) {
    final s = project.settings;
    return Panel(
      title: t.model.safety,
      trailing: Text(t.model.safetyHint, style: Styles.hint),
      child: _row([
        _limit(t, t.model.phaseMargin, 'phase_margin_deg', s.phaseMargin, 30, 90, '°', redesign: true),
        _limit(t, t.model.gainMargin, 'gain_margin_db', s.gainMargin, 6, 40, 'dB', redesign: true),
        _limit(t, t.model.limit, 'out_limit_dbfs', s.outLimitDbfs, -40, 0, 'dBFS', redesign: true),
      ]),
    );
  }

  Widget _key(BuildContext context, Translations t) {
    final made = project.settings.hasKey;
    return Panel(
      title: t.model.key,
      trailing: Tag(made ? t.model.keyMade : t.model.keyMissing, tone: made ? Tone.good : Tone.warning),
      child: Column(
        crossAxisAlignment: CrossAxisAlignment.stretch,
        children: [
          Text(t.model.keyHint, style: Styles.hint),
          const SizedBox(height: 8),
          Align(
            alignment: Alignment.centerRight,
            child: made
                ? Button(
                    t.model.showInFolder,
                    onPressed: () => showInSystem(project.path('design_key.h'), select: true),
                  )
                : Button(t.model.keyCreate, onPressed: () => _createKey(context, t)),
          ),
        ],
      ),
    );
  }

  Future<void> _createKey(BuildContext context, Translations t) async {
    final messenger = ScaffoldMessenger.of(context);
    try {
      await project.createKey();
    } on OadException {
      messenger.showSnackBar(SnackBar(content: Text(t.error.key)));
    }
  }

  Widget _folder(Translations t) => Panel(
    title: t.model.folder,
    child: Column(
      crossAxisAlignment: CrossAxisAlignment.stretch,
      children: [
        SelectableText(project.folder, style: Styles.hint),
        const SizedBox(height: 8),
        Align(
          alignment: Alignment.centerRight,
          child: Button(t.model.openFolder, onPressed: () => showInSystem(project.folder)),
        ),
      ],
    ),
  );
}
