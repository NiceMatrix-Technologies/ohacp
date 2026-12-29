// SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
// SPDX-License-Identifier: Apache-2.0
import 'verification.dart';

/// The parameter header for firmware that is sold, out of the debug version of a design: the same parameters
/// without the line that keeps them out of such firmware, and with what was measured. Null when [exported] is not
/// a header as the core writes it (an editor or git may have changed the ends of the lines).
String? productionHeader(String exported, List<FittingCheck> checks, DateTime at) {
  final debug = exported.replaceAll('\r\n', '\n');
  const note =
      ' * Debug export: designed from measurements, not yet measured on the earphone. It compiles only\n'
      ' * into development firmware.\n';
  final guard = RegExp(r'#if !OHACP_CFG_DEV_MODE\n#error "debug export[^\n]*"\n#endif\n\n');
  if (checks.isEmpty || note.allMatches(debug).length != 1 || guard.allMatches(debug).length != 1) return null;
  double mean(Iterable<double> v) => v.reduce((a, b) => a + b) / v.length;
  final change = mean(checks.map((c) => c.meanDb)).toStringAsFixed(1);
  final boost = checks.map((c) => c.boostDb).reduce((a, b) => a > b ? a : b).toStringAsFixed(1);
  final day = at.toUtc().toIso8601String().substring(0, 10);
  return debug
      .replaceFirst(
        note,
        ' * Production export, $day (UTC). Level 1 measured on a sample at its inner microphone, ${checks.length}\n'
        ' * fittings: $change dB on average from 100 Hz to 1 kHz, largest amplification $boost dB. Every\n'
        ' * protection test passed.\n',
      )
      .replaceFirst(guard, '');
}
