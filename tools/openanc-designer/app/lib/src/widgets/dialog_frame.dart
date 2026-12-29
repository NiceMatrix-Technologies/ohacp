// SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
// SPDX-License-Identifier: Apache-2.0
import 'package:material_ui/material_ui.dart';

import '../theme.dart';

/// The frame of every dialog: title, content, buttons at the bottom.
class DialogFrame extends StatelessWidget {
  const DialogFrame({
    super.key,
    required this.title,
    required this.children,
    required this.buttons,
    this.leading,
    this.width = 460,
  });

  final String title;
  final List<Widget> children, buttons;

  /// A button at the other side.
  final Widget? leading;
  final double width;

  @override
  Widget build(BuildContext context) => Dialog(
    backgroundColor: Tokens.surface,
    shape: RoundedRectangleBorder(borderRadius: BorderRadius.circular(16)),
    child: SizedBox(
      width: width,
      child: SingleChildScrollView(
        padding: const EdgeInsets.fromLTRB(22, 20, 22, 20),
        child: Column(
          mainAxisSize: MainAxisSize.min,
          crossAxisAlignment: CrossAxisAlignment.stretch,
          children: [
            Text(title, style: Styles.h2.copyWith(fontSize: 17, fontWeight: FontWeight.w700)),
            for (final c in children) Padding(padding: const EdgeInsets.only(top: 12), child: c),
            const SizedBox(height: 16),
            Row(
              children: [
                ?leading,
                const Spacer(),
                for (final b in buttons) Padding(padding: const EdgeInsets.only(left: 8), child: b),
              ],
            ),
          ],
        ),
      ),
    ),
  );
}

enum StageMark { waiting, running, done, failed }

/// One step of something that takes a while.
class StageLine extends StatelessWidget {
  const StageLine(this.mark, this.name, {super.key, this.hint, this.progress});

  final StageMark mark;
  final String name;
  final String? hint;

  /// 0 to 1, for the bar below; null: no bar.
  final double? progress;

  @override
  Widget build(BuildContext context) => Row(
    crossAxisAlignment: CrossAxisAlignment.start,
    children: [
      SizedBox(
        width: 20,
        child: Text(
          switch (mark) {
            StageMark.waiting => '○',
            StageMark.running => '●',
            StageMark.done => '✓',
            StageMark.failed => '×',
          },
          textAlign: TextAlign.center,
          style: Styles.body.copyWith(
            fontWeight: FontWeight.w700,
            color: switch (mark) {
              StageMark.waiting => Tokens.textSecondary,
              StageMark.running => Tokens.accent,
              StageMark.done => Tokens.success,
              StageMark.failed => Tokens.danger,
            },
          ),
        ),
      ),
      const SizedBox(width: 10),
      Expanded(
        child: Column(
          crossAxisAlignment: CrossAxisAlignment.stretch,
          children: [
            Text(name, style: Styles.body),
            if (hint != null) Text(hint!, style: Styles.hint),
            if (progress != null)
              Padding(
                padding: const EdgeInsets.only(top: 6),
                child: LinearProgressIndicator(
                  value: progress,
                  minHeight: 6,
                  borderRadius: BorderRadius.circular(3),
                  color: Tokens.accent,
                  backgroundColor: Tokens.border,
                ),
              ),
          ],
        ),
      ),
    ],
  );
}

/// What went wrong, in red.
class Problem extends StatelessWidget {
  const Problem(this.text, {super.key, this.detail = ''});

  final String text, detail;

  @override
  Widget build(BuildContext context) => Column(
    crossAxisAlignment: CrossAxisAlignment.stretch,
    children: [
      Text(text, style: Styles.body.copyWith(color: Tokens.danger)),
      if (detail.isNotEmpty)
        SelectableText(
          detail,
          style: Styles.hint.copyWith(fontFamily: 'Menlo', fontFamilyFallback: const ['Consolas']),
        ),
    ],
  );
}
