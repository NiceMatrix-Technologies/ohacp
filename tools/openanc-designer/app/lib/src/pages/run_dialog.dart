// SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
// SPDX-License-Identifier: Apache-2.0
import 'package:material_ui/material_ui.dart';

import '../../i18n/strings.g.dart';
import '../device/device_texts.dart';
import '../device/stage_run.dart';
import '../widgets/basics.dart';
import '../widgets/dialog_frame.dart';

/// A dialog that carries out a [StageRun]: its steps with their progress, and a problem in words.
class RunDialog extends StatelessWidget {
  const RunDialog(this.run, {super.key, required this.title, required this.children, this.buttons});

  final StageRun<Object?> run;
  final String title;

  /// Called again whenever something changes.
  final List<Widget> Function() children;

  /// Instead of the usual ones, when there are any now.
  final List<Widget>? Function()? buttons;

  @override
  Widget build(BuildContext context) => ListenableBuilder(
    listenable: run,
    builder: (context, _) {
      final t = context.t;
      return DialogFrame(
        title: title,
        buttons:
            buttons?.call() ??
            [
              if (run.finished)
                Button(t.run.close, primary: true, onPressed: () => Navigator.pop(context))
              else ...[
                Button(
                  run.running ? t.run.stop : t.connect.cancel,
                  onPressed: () {
                    run.stop();
                    Navigator.pop(context);
                  },
                ),
                if (!run.running)
                  Button(run.failure == null ? t.run.begin : t.connect.retry, primary: true, onPressed: run.start),
              ],
            ],
        children: [
          ...children(),
          if (run.failure case final code?) Problem(deviceProblem(t, code), detail: run.detail),
        ],
      );
    },
  );
}

/// The line of one step of a [StageRun].
class RunLine<S> extends StatelessWidget {
  const RunLine(this.run, this.stage, this.name, {super.key, required this.hint, this.beside = false});

  final StageRun<S> run;
  final S stage;
  final String name, hint;

  /// It goes on beside another stage, which shows the progress.
  final bool beside;

  @override
  Widget build(BuildContext context) {
    final t = context.t, state = run.states[stage]!, running = state == StageState.running && !beside;
    final rest = run.secondsLeft == null ? t.run.copying : t.run.left(seconds: run.secondsLeft!);
    return StageLine(
      switch (state) {
        StageState.waiting || StageState.skipped => StageMark.waiting,
        StageState.running => StageMark.running,
        StageState.done => StageMark.done,
        StageState.failed => StageMark.failed,
      },
      name,
      hint: [if (hint.isNotEmpty) hint, if (running && run.done > 0) rest].join(' · '),
      progress: running ? run.done : null,
    );
  }
}
