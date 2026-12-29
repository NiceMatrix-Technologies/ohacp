// SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
// SPDX-License-Identifier: Apache-2.0
import 'package:material_ui/material_ui.dart';

import '../../i18n/strings.g.dart';
import '../theme.dart';
import '../widgets/basics.dart';
import '../widgets/dialog_frame.dart';
import '../widgets/fields.dart';

typedef Band = ({double from, double to, double outside});

/// A frequency band of its own, and the gain limit outside of it (one limit for all filters).
class BandDialog extends StatefulWidget {
  const BandDialog({super.key, required this.title, required this.band, required this.outside, required this.most});

  final String title;
  final (double, double) band;
  final double outside, most;

  static Future<Band?> show(
    BuildContext context, {
    required String title,
    required (double, double) band,
    required double outside,
    required double most,
  }) => showDialog<Band>(
    context: context,
    builder: (_) => BandDialog(title: title, band: band, outside: outside, most: most),
  );

  @override
  State<BandDialog> createState() => _BandDialogState();
}

class _BandDialogState extends State<BandDialog> {
  late double? from = widget.band.$1, to = widget.band.$2, outside = widget.outside;

  bool get _ok => from != null && to != null && outside != null && from! < to!;

  @override
  Widget build(BuildContext context) {
    final t = context.t;
    return DialogFrame(
      title: widget.title,
      width: 400,
      buttons: [
        Button(t.bandDialog.cancel, onPressed: () => Navigator.pop(context)),
        Button(
          t.bandDialog.ok,
          primary: true,
          onPressed: _ok ? () => Navigator.pop(context, (from: from!, to: to!, outside: outside!)) : null,
        ),
      ],
      children: [
        Row(
          crossAxisAlignment: CrossAxisAlignment.start,
          children: [
            Expanded(child: _number(t.bandDialog.from, from!, 20, widget.most, 'Hz', (v) => from = v)),
            const SizedBox(width: 14),
            Expanded(child: _number(t.bandDialog.to, to!, 20, widget.most, 'Hz', (v) => to = v)),
          ],
        ),
        _number(t.bandDialog.outside, outside!, 0, 20, 'dB', (v) => outside = v),
        Text(t.bandDialog.hint, style: Styles.body.copyWith(color: Tokens.textSecondary)),
      ],
    );
  }

  Widget _number(String label, double value, double low, double high, String unit, void Function(double?) set) =>
      NumberEntry(
        key: ValueKey(label),
        label: label,
        value: value,
        low: low,
        high: high,
        unit: unit,
        live: true,
        rangeText: context.t.model.range(from: low.round(), to: high.round()),
        onSaved: (v) => setState(() => set(v)),
      );
}
