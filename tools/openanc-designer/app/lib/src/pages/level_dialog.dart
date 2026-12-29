// SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
// SPDX-License-Identifier: Apache-2.0
import 'package:material_ui/material_ui.dart';

import '../../i18n/strings.g.dart';
import '../format.dart';
import '../project/settings.dart';
import '../theme.dart';
import '../widgets/basics.dart';
import '../widgets/dialog_frame.dart';
import '../widgets/fields.dart';

/// The levels of the earphone: how much of each filter they use.
class LevelDialog extends StatefulWidget {
  const LevelDialog(this.levels, {super.key, required this.feedback});

  final List<Level> levels;

  /// The project uses the feedback filter.
  final bool feedback;

  static const most = 8;

  static Future<List<Level>?> show(BuildContext context, List<Level> levels, {required bool feedback}) =>
      showDialog<List<Level>>(
        context: context,
        builder: (_) => LevelDialog(levels, feedback: feedback),
      );

  @override
  State<LevelDialog> createState() => _LevelDialogState();
}

class _Row {
  _Row(this.name, this.ff, this.fb);

  final Key key = UniqueKey();
  final String name;

  /// Percent; null while the field is not valid.
  double? ff, fb;

  bool get ok => ff != null && fb != null && ff! + fb! > 0;
}

class _LevelDialogState extends State<LevelDialog> {
  late final rows = [for (final l in widget.levels) _Row(l.name, _percent(l.ff), _percent(l.fb))];

  static double _percent(double v) => (v * 1000).round() / 10;

  void _add() {
    // Names the app knows come first; afterwards numbers.
    final used = {for (final r in rows) r.name};
    final name = [
      'strong',
      'medium',
      'weak',
      'wind',
      for (var i = 1; i <= LevelDialog.most; i++) 'level$i',
    ].firstWhere((n) => !used.contains(n));
    setState(() => rows.add(_Row(name, 50, widget.feedback ? 50 : 0)));
  }

  @override
  Widget build(BuildContext context) {
    final t = context.t;
    return DialogFrame(
      title: t.levelDialog.title,
      width: 540,
      leading: Button(t.levelDialog.add, onPressed: rows.length < LevelDialog.most ? _add : null),
      buttons: [
        Button(t.bandDialog.cancel, onPressed: () => Navigator.pop(context)),
        Button(
          t.bandDialog.ok,
          primary: true,
          onPressed: rows.every((r) => r.ok)
              ? () => Navigator.pop(context, [for (final r in rows) Level(r.name, r.ff! / 100, r.fb! / 100)])
              : null,
        ),
      ],
      children: [
        for (final (i, r) in rows.indexed)
          Row(
            key: r.key,
            crossAxisAlignment: CrossAxisAlignment.end,
            children: [
              Expanded(
                child: Padding(
                  padding: const EdgeInsets.only(bottom: 10),
                  child: Text(
                    i == 0 ? t.levelDialog.first(name: levelName(t, r.name)) : levelName(t, r.name),
                    style: Styles.body,
                  ),
                ),
              ),
              _share(t.design.feedforward, r.ff ?? 0, (v) => r.ff = v),
              const SizedBox(width: 10),
              if (widget.feedback) _share(t.design.feedback, r.fb ?? 0, (v) => r.fb = v),
              TextButton(
                onPressed: rows.length > 1 ? () => setState(() => rows.remove(r)) : null,
                child: Text(t.levelDialog.delete, style: Styles.hint),
              ),
            ],
          ),
        Text(t.levelDialog.hint, style: Styles.body.copyWith(color: Tokens.textSecondary)),
      ],
    );
  }

  Widget _share(String label, double value, void Function(double?) set) => SizedBox(
    width: 112,
    child: NumberEntry(
      label: label,
      value: value,
      low: 0,
      high: 100,
      unit: '%',
      live: true,
      onSaved: (v) => setState(() => set(v)),
    ),
  );
}
