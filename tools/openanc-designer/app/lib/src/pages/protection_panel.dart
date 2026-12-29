// SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
// SPDX-License-Identifier: Apache-2.0
import 'package:material_ui/material_ui.dart';

import '../../i18n/strings.g.dart';
import '../project/verification.dart';
import '../theme.dart';
import '../widgets/basics.dart';
import 'protection_dialog.dart';

/// The protection tests of a design, and the button for the next one.
class ProtectionPanel extends StatelessWidget {
  const ProtectionPanel(this.checks, {super.key, required this.onStart});

  final Map<ProtectionTest, ProtectionCheck> checks;

  /// With the tests that did not pass yet; null while there is no design.
  final void Function(List<ProtectionTest> tests)? onStart;

  @override
  Widget build(BuildContext context) {
    final t = context.t, all = ProtectionTest.values;
    final left = [
      for (final test in all)
        if (!(checks[test]?.passes ?? false)) test,
    ];
    return Panel(
      title: t.verify.protection,
      trailing: Tag('${all.length - left.length} / ${all.length}', tone: left.isEmpty ? Tone.good : Tone.warning),
      child: Column(
        crossAxisAlignment: CrossAxisAlignment.stretch,
        children: [
          for (final test in all) _line(t, test, checks[test]),
          const SizedBox(height: 8),
          Align(
            alignment: Alignment.centerRight,
            child: Button(
              t.verify.startNext,
              primary: true,
              onPressed: onStart == null || left.isEmpty ? null : () => onStart!(left),
            ),
          ),
        ],
      ),
    );
  }

  Widget _line(Translations t, ProtectionTest test, ProtectionCheck? check) {
    final (mark, color, result) = switch (check) {
      null => ('○', Tokens.textSecondary, t.verify.pending),
      final c when !c.passes => ('×', Tokens.danger, t.verify.howled),
      final c when c.stopped && c.fallsMs > 0 => ('✓', Tokens.success, t.verify.stoppedAfter(ms: c.fallsMs.round())),
      final c when c.stopped => ('✓', Tokens.success, t.verify.stopped),
      _ => ('✓', Tokens.success, t.verify.quiet),
    };
    return Padding(
      padding: const EdgeInsets.symmetric(vertical: 3),
      child: Row(
        crossAxisAlignment: CrossAxisAlignment.start,
        children: [
          Text(
            '$mark ',
            style: Styles.body.copyWith(color: color, fontWeight: FontWeight.w700),
          ),
          Expanded(
            child: Text.rich(
              TextSpan(
                children: [
                  TextSpan(text: '${protectionName(t, test)}${t.verify.colon}'),
                  TextSpan(
                    text: result,
                    style: check == null || !check.passes ? const TextStyle(fontWeight: FontWeight.w600) : null,
                  ),
                ],
              ),
              style: Styles.body,
            ),
          ),
        ],
      ),
    );
  }
}
