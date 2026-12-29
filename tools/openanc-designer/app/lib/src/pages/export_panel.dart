// SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
// SPDX-License-Identifier: Apache-2.0
import 'dart:io';

import 'package:file_selector/file_selector.dart';
import 'package:material_ui/material_ui.dart';

import '../../i18n/strings.g.dart';
import '../project/production.dart';
import '../project/project.dart';
import '../project/verification.dart';
import '../theme.dart';
import '../widgets/basics.dart';

/// The files of a design for the firmware and the archive.
class ExportPanel extends StatelessWidget {
  const ExportPanel(this.project, this.design, {super.key});

  final Project project;
  final int? design;

  @override
  Widget build(BuildContext context) {
    final t = context.t, design = this.design, header = 'anc_${project.settings.id}.h';
    final left = design == null ? Project.wanted + ProtectionTest.values.length : project.missing(design);
    VoidCallback? copy(String name) =>
        design == null ? null : () => _save(context, name, (to) => _file(design, name).copy(to));
    return Panel(
      title: t.verify.export,
      child: Column(
        crossAxisAlignment: CrossAxisAlignment.stretch,
        children: [
          _row(
            t.verify.header,
            t.verify.headerHint(file: header),
            Button(t.verify.exportDebug, onPressed: copy(header)),
          ),
          const Divider(height: 1, color: Tokens.border),
          _row(t.verify.report, t.verify.reportHint, Button(t.verify.exportReport, onPressed: copy('report.md'))),
          const Divider(height: 1, color: Tokens.border),
          _row(t.verify.vendor, t.verify.vendorHint, Button(t.verify.vendorNone)),
          const SizedBox(height: 4),
          Text(t.verify.productionHint, style: Styles.hint),
          const SizedBox(height: 6),
          if (left > 0 || design == null)
            Button(t.verify.production(count: left))
          else
            Button(
              t.verify.productionReady,
              primary: true,
              onPressed: () => _save(context, header, (to) async {
                final text = productionHeader(
                  _file(design, header).readAsStringSync(),
                  project.passedChecks(design),
                  DateTime.now(),
                );
                if (text == null) throw const FileSystemException('not a debug export');
                await File(to).writeAsString(text, flush: true);
              }),
            ),
        ],
      ),
    );
  }

  Widget _row(String title, String hint, Widget button) => Padding(
    padding: const EdgeInsets.symmetric(vertical: 8),
    child: Row(
      children: [
        Expanded(
          child: Column(
            crossAxisAlignment: CrossAxisAlignment.start,
            children: [
              Text(title, style: Styles.body.copyWith(fontWeight: FontWeight.w600)),
              Text(hint, style: Styles.hint),
            ],
          ),
        ),
        const SizedBox(width: 10),
        button,
      ],
    ),
  );

  File _file(int design, String name) => File(project.path('designs', '$design/$name'));

  /// Writes a file to where the user wants it.
  static Future<void> _save(BuildContext context, String name, Future<void> Function(String to) write) async {
    final messenger = ScaffoldMessenger.of(context), t = context.t;
    final to = await getSaveLocation(suggestedName: name);
    if (to == null) return;
    try {
      await write(to.path);
      messenger.showSnackBar(SnackBar(content: Text(t.verify.exported(path: to.path))));
    } on FileSystemException {
      messenger.showSnackBar(SnackBar(content: Text(t.error.export)));
    }
  }
}
