// SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
// SPDX-License-Identifier: Apache-2.0
import 'package:material_ui/material_ui.dart';

import '../../i18n/strings.g.dart';
import '../advice/advice.dart';
import '../theme.dart';
import '../widgets/basics.dart';
import '../widgets/dialog_frame.dart';
import 'advice_texts.dart';

/// The most important suggestion, above a page, and the way to all of them.
class AdviceStrip extends StatelessWidget {
  const AdviceStrip(this.advice, {super.key, required this.onDo});

  final List<Advice> advice;
  final ValueChanged<Advice> onDo;

  @override
  Widget build(BuildContext context) {
    final t = context.t;
    return Container(
      padding: const EdgeInsets.fromLTRB(12, 7, 8, 7),
      decoration: BoxDecoration(color: Tokens.notice, borderRadius: BorderRadius.circular(10)),
      child: Row(
        children: [
          Tag(t.advice.badge),
          const SizedBox(width: 10),
          Expanded(
            child: Text(
              adviceWords(t, advice.first).short,
              maxLines: 2,
              overflow: TextOverflow.ellipsis,
              style: Styles.body,
            ),
          ),
          const SizedBox(width: 10),
          Button(
            t.advice.all(count: advice.length),
            small: true,
            onPressed: () => AdviceDialog.show(context, advice, onDo),
          ),
        ],
      ),
    );
  }
}

/// Every suggestion with its reason and the button that carries it out.
class AdviceDialog extends StatelessWidget {
  const AdviceDialog(this.advice, {super.key, required this.onDo});

  final List<Advice> advice;
  final ValueChanged<Advice> onDo;

  static Future<void> show(BuildContext context, List<Advice> advice, ValueChanged<Advice> onDo) => showDialog<void>(
    context: context,
    builder: (_) => AdviceDialog(advice, onDo: onDo),
  );

  @override
  Widget build(BuildContext context) {
    final t = context.t;
    return DialogFrame(
      title: t.advice.title,
      width: 620,
      buttons: [Button(t.advice.close, primary: true, onPressed: () => Navigator.pop(context))],
      children: [
        for (final a in advice) ...[
          const Divider(height: 1, color: Tokens.border),
          _item(context, a, adviceWords(t, a)),
        ],
        Text(t.advice.note, style: Styles.hint),
      ],
    );
  }

  Widget _item(BuildContext context, Advice a, ({String title, String text, String button, String short}) words) => Row(
    children: [
      Expanded(
        child: Column(
          crossAxisAlignment: CrossAxisAlignment.start,
          children: [
            Text(words.title, style: Styles.body.copyWith(fontWeight: FontWeight.w600)),
            const SizedBox(height: 2),
            Text(words.text, style: Styles.hint),
          ],
        ),
      ),
      if (words.button.isNotEmpty) ...[
        const SizedBox(width: 16),
        Button(
          words.button,
          onPressed: () {
            Navigator.pop(context);
            onDo(a);
          },
        ),
      ],
    ],
  );
}
