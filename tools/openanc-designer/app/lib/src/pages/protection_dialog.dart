// SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
// SPDX-License-Identifier: Apache-2.0
import 'package:material_ui/material_ui.dart';

import '../../i18n/strings.g.dart';
import '../device/device.dart';
import '../device/protection_run.dart';
import '../project/project.dart';
import '../project/verification.dart';
import '../theme.dart';
import '../widgets/basics.dart';
import '../widgets/dialog_frame.dart';
import 'run_dialog.dart';

String protectionName(Translations t, ProtectionTest test) => switch (test) {
  ProtectionTest.cupped => t.verify.cupped,
  ProtectionTest.pulled => t.verify.pulled,
  ProtectionTest.impact => t.verify.impact,
  ProtectionTest.blocked => t.verify.blocked,
};

/// One protection test: what to do, then what was recorded and the question what was to be heard.
class ProtectionDialog extends StatefulWidget {
  const ProtectionDialog(this.run, {super.key, this.last = false});

  final ProtectionRun run;

  /// No other test follows.
  final bool last;

  /// The tests from [first] on, as long as they pass.
  static Future<void> show(
    BuildContext context,
    Project project,
    Device device,
    int design,
    List<ProtectionTest> tests,
  ) async {
    for (final test in tests) {
      final run = ProtectionRun(project, device, design, test);
      final next = await showDialog<bool>(
        context: context,
        barrierDismissible: false,
        builder: (_) => ProtectionDialog(run, last: test == tests.last),
      );
      run.dispose();
      if (next != true || !context.mounted) return;
    }
  }

  @override
  State<ProtectionDialog> createState() => _ProtectionDialogState();
}

class _ProtectionDialogState extends State<ProtectionDialog> {
  bool? _heard;

  ProtectionRun get run => widget.run;

  @override
  Widget build(BuildContext context) {
    final t = context.t;
    return RunDialog(
      run,
      title: t.protection.title(
        number: run.test.index + 1,
        count: ProtectionTest.values.length,
        name: protectionName(t, run.test),
      ),
      children: () => run.finished ? _result(t, run.result!) : [_task(t), if (run.running) _now(t)],
      buttons: () => run.finished ? _answers(t, run.result!) : null,
    );
  }

  Widget _task(Translations t) => Text(switch (run.test) {
    ProtectionTest.cupped => t.protection.cupped(listen: t.protection.listen),
    ProtectionTest.pulled => t.protection.pulled(listen: t.protection.listen),
    ProtectionTest.impact => t.protection.impact(listen: t.protection.listen),
    ProtectionTest.blocked => t.protection.blocked(listen: t.protection.listen),
  }, style: Styles.body.copyWith(color: Tokens.textSecondary));

  Widget _now(Translations t) => RunLine(run, run.test, switch (run.test) {
    ProtectionTest.cupped => t.protection.nowCupped,
    ProtectionTest.pulled => t.protection.nowPulled,
    ProtectionTest.impact => t.protection.nowImpact,
    ProtectionTest.blocked => t.protection.nowBlocked,
  }, hint: '');

  List<Widget> _result(Translations t, ProtectionCheck c) {
    final longest = c.longestMs.round(), falls = c.fallsMs.round();
    const limit = ProtectionCheck.longestAllowedMs;
    return [
      c.howls
          ? StageLine(
              StageMark.failed,
              t.protection.howl,
              hint: t.protection.howlHint(ms: longest, limit: limit),
            )
          : StageLine(
              StageMark.done,
              t.protection.noHowl,
              hint: longest == 0 ? t.protection.noHowlHint : t.protection.shortHowl(ms: longest, limit: limit),
            ),
      if (c.stopped)
        StageLine(
          StageMark.done,
          t.protection.stopped,
          hint: longest == 0 ? null : t.protection.stoppedAfter(ms: falls),
        )
      else
        StageLine(
          c.howls ? StageMark.failed : StageMark.done,
          t.protection.running,
          hint: c.howls ? t.protection.runningBad : t.protection.runningFine,
        ),
      Labelled(
        t.protection.question,
        Segments(
          options: {false: t.protection.no, true: t.protection.yes},
          selected: _heard,
          onSelected: (heard) => setState(() => _heard = heard),
        ),
      ),
    ];
  }

  List<Widget> _answers(Translations t, ProtectionCheck c) {
    final heard = _heard, fails = c.howls || (heard ?? false);
    return [
      Button(
        t.protection.again,
        onPressed: () {
          setState(() => _heard = null);
          run.again();
        },
      ),
      Button(
        fails
            ? t.protection.failed
            : widget.last
            ? t.protection.last
            : t.protection.next,
        primary: true,
        onPressed: heard == null
            ? null
            : () {
                run.answer(heard: heard);
                Navigator.pop(context, !fails);
              },
      ),
    ];
  }
}
