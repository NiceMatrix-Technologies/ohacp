// SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
// SPDX-License-Identifier: Apache-2.0
import 'package:material_ui/material_ui.dart';

import '../../i18n/strings.g.dart';
import '../core/oad.dart';
import '../theme.dart';
import '../widgets/basics.dart';

/// What went wrong in the app's words, and the core's own text below for the engineer.
class FailurePanel extends StatelessWidget {
  const FailurePanel(this.failure, {super.key});

  final OadException failure;

  @override
  Widget build(BuildContext context) {
    final t = context.t, design = failure.stage == OadStage.design;
    return Container(
      padding: const EdgeInsets.all(14),
      decoration: BoxDecoration(
        color: Tokens.surface,
        border: Border.all(color: Tokens.danger),
        borderRadius: BorderRadius.circular(14),
      ),
      child: Column(
        crossAxisAlignment: CrossAxisAlignment.stretch,
        children: [
          Row(
            children: [
              Expanded(
                child: Text(switch (failure.stage) {
                  OadStage.project => t.error.project,
                  OadStage.measurements => t.error.measurements,
                  OadStage.design => t.design.notFound,
                  OadStage.export => t.error.export,
                  OadStage.path || OadStage.howl || OadStage.ear || OadStage.import => t.error.path,
                  OadStage.key => t.error.key,
                  OadStage.internal => t.error.internal,
                }, style: Styles.h2),
              ),
              if (design) Tag(t.design.cannotExport, tone: Tone.bad),
            ],
          ),
          const SizedBox(height: 6),
          if (design)
            Text(t.error.design, style: Styles.hint)
          else
            SelectableText(
              failure.detail,
              style: Styles.hint.copyWith(fontFamily: 'Menlo', fontFamilyFallback: const ['Consolas']),
            ),
        ],
      ),
    );
  }
}
