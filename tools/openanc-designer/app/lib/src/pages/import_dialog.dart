// SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
// SPDX-License-Identifier: Apache-2.0
import 'dart:io';

import 'package:file_selector/file_selector.dart';
import 'package:material_ui/material_ui.dart';

import '../../i18n/strings.g.dart';
import '../core/oad.dart';
import '../device/fitting_run.dart';
import '../format.dart';
import '../project/import_file.dart';
import '../project/project.dart';
import '../project/project_texts.dart';
import '../theme.dart';
import '../widgets/basics.dart';
import '../widgets/dialog_frame.dart';
import '../widgets/fields.dart';
import 'measure_parts.dart';

/// Takes over files of other measuring software: says what each holds, and what is wrong with it.
class ImportDialog extends StatefulWidget {
  const ImportDialog(this.project, this.files, {super.key});

  final Project project;
  final List<ImportFile> files;

  static Future<void> show(BuildContext context, Project project) async {
    final files = await _pick(context, project, const []);
    if (files.isEmpty || !context.mounted) return;
    await showDialog<void>(context: context, barrierDismissible: false, builder: (_) => ImportDialog(project, files));
    if (project.canDesign) project.design().ignore();
  }

  static Future<List<ImportFile>> _pick(BuildContext context, Project project, List<ImportFile> before) async {
    final types = XTypeGroup(
      label: context.t.importDialog.types,
      extensions: const ['csv', 'txt', 'frd', 'wav'],
      uniformTypeIdentifiers: const ['public.text', 'public.data'],
    );
    final all = [...before];
    for (final f in await openFiles(acceptedTypeGroups: [types])) {
      all.add(await ImportFile.look(f.path, project, all));
    }
    return all;
  }

  @override
  State<ImportDialog> createState() => _ImportDialogState();
}

class _ImportDialogState extends State<ImportDialog> {
  late List<ImportFile> _files = widget.files;
  bool _busy = false;

  /// Names of the files that could not be taken over after all.
  final _failed = <String>[];

  Project get project => widget.project;

  Future<void> _add() async {
    final all = await ImportDialog._pick(context, project, _files);
    if (mounted) setState(() => _files = all);
  }

  Future<void> _import(List<ImportFile> good) async {
    setState(() => _busy = true);
    _failed.clear();
    for (final f in good) {
      try {
        await f.into(project);
      } on OadException {
        _failed.add(f.name);
      } on FileSystemException {
        _failed.add(f.name);
      }
    }
    project.readFiles();
    if (!mounted) return;
    if (_failed.isEmpty) return Navigator.pop(context);
    setState(() {
      _busy = false;
      _files = [
        for (final f in _files)
          if (!good.contains(f) || _failed.contains(f.name)) f,
      ];
    });
  }

  @override
  Widget build(BuildContext context) {
    final t = context.t;
    final good = [
      for (final f in _files)
        if (f.problem(project, _files) == null) f,
    ];
    Widget cell(Widget child) => Padding(
      padding: const EdgeInsets.symmetric(horizontal: 5, vertical: 6),
      child: child,
    );
    return DialogFrame(
      title: t.importDialog.title,
      width: 860,
      leading: Button(t.importDialog.add, onPressed: _busy ? null : _add),
      buttons: [
        Button(t.connect.cancel, onPressed: _busy ? null : () => Navigator.pop(context)),
        Button(
          t.importDialog.start(count: good.length),
          primary: true,
          onPressed: _busy || good.isEmpty ? null : () => _import(good),
        ),
      ],
      children: [
        Text(t.importDialog.hint, style: Styles.body.copyWith(color: Tokens.textSecondary)),
        Table(
          defaultVerticalAlignment: TableCellVerticalAlignment.middle,
          columnWidths: const {
            0: FlexColumnWidth(1.5),
            1: FlexColumnWidth(1.6),
            2: FlexColumnWidth(1.4),
            3: FlexColumnWidth(0.6),
            4: FlexColumnWidth(1.9),
          },
          border: const TableBorder(horizontalInside: BorderSide(color: Tokens.border)),
          children: [
            TableRow(
              children: [
                for (final h in [
                  t.importDialog.file,
                  t.importDialog.content,
                  t.importDialog.use,
                  t.measure.fitting,
                  t.importDialog.check,
                ])
                  cell(Text(h, style: Styles.label)),
              ],
            ),
            for (final f in _files)
              TableRow(
                children: [
                  cell(Text(f.name, style: _small, maxLines: 2, overflow: TextOverflow.ellipsis)),
                  cell(_content(t, f)),
                  cell(
                    Choice(
                      options: {for (final p in f.uses) p: pathName(t, p)},
                      value: f.uses.contains(f.path) ? f.path : f.uses.first,
                      onSelected: (p) => setState(() => f.path = p),
                    ),
                  ),
                  cell(
                    f.path.once
                        ? const Text('–', style: _small)
                        : Choice(
                            options: {for (var k = 1; k <= Project.most; k++) k: '$k'},
                            value: f.fitting,
                            onSelected: (k) => setState(() => f.fitting = k),
                          ),
                  ),
                  cell(_verdict(t, f)),
                ],
              ),
          ],
        ),
        Text(t.importDialog.pairs, style: Styles.hint),
        Notice(t.importDialog.delay),
        for (final name in _failed) Problem(t.importDialog.failed(file: name)),
      ],
    );
  }

  static const _small = TextStyle(fontSize: 12, height: 1.4);

  Widget _content(Translations t, ImportFile f) {
    if (f.covers == null && f.columns == 0 && !f.recording) return const Text('–', style: _small);
    if (f.recording) {
      return Text(
        t.importDialog.recording(rate: plain(f.rateHz / 1000, 1), seconds: plain(f.seconds, 0)),
        style: _small,
      );
    }
    return Choice(
      options: {
        for (final m in f.meanings)
          m: switch (m) {
            Meaning.complex => t.importDialog.complex,
            Meaning.polar => t.importDialog.polar,
            Meaning.level => t.importDialog.level,
          },
      },
      value: f.meaning ?? Meaning.level,
      onSelected: (m) async {
        await f.read(m);
        if (mounted) setState(() {});
      },
    );
  }

  Widget _verdict(Translations t, ImportFile f) {
    final (lo, hi) = project.settings.grid;
    final covers = f.covers == null ? '' : frequencyBand(f.covers!);
    final problem = f.problem(project, _files);
    final weak = f.recording && f.coherence < FittingRun.minNoiseCoherence;
    final (mark, color, text) = switch (problem) {
      ImportProblem.unreadable => ('×', Tokens.danger, t.importDialog.unreadable),
      ImportProblem.noPhase => ('×', Tokens.danger, t.importDialog.noPhase),
      ImportProblem.backwards => ('×', Tokens.danger, t.importDialog.backwards),
      ImportProblem.twice => ('×', Tokens.danger, t.importDialog.twice),
      ImportProblem.range => (
        '×',
        Tokens.danger,
        t.importDialog.range(from: frequency(lo), to: frequency(hi), covers: covers),
      ),
      null when f.replaces(project) => ('!', Tokens.warning, t.importDialog.replaces),
      null when f.recording => (
        weak ? '!' : '✓',
        weak ? Tokens.warning : Tokens.success,
        t.importDialog.coherence(value: f.coherence.toStringAsFixed(2)),
      ),
      null => ('✓', Tokens.success, covers),
    };
    return Text.rich(
      TextSpan(
        style: _small,
        children: [
          TextSpan(
            text: '$mark ',
            style: TextStyle(color: color, fontWeight: FontWeight.w700),
          ),
          TextSpan(text: text),
        ],
      ),
    );
  }
}
