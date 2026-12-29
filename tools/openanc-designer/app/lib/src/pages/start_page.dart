// SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
// SPDX-License-Identifier: Apache-2.0
import 'dart:io';

import 'package:file_selector/file_selector.dart';
import 'package:material_ui/material_ui.dart';
import 'package:path/path.dart' as p;

import '../../i18n/strings.g.dart';
import '../core/oad.dart';
import '../device/device.dart';
import '../format.dart';
import '../learn/example.dart';
import '../learn/guide.dart';
import '../project/project.dart';
import '../project/recents.dart';
import '../system.dart';
import '../theme.dart';
import '../widgets/basics.dart';
import 'failure_panel.dart';
import 'workspace.dart';

/// The first window: a new project, or one from before.
class StartPage extends StatefulWidget {
  const StartPage({super.key, this.recents, this.open});

  final Recents? recents;

  /// A folder to open at once (from the command line).
  final String? open;

  @override
  State<StartPage> createState() => _StartPageState();
}

class _StartPageState extends State<StartPage> {
  late List<RecentProject> _recent = widget.recents?.read() ?? const [];
  OadException? _failure;
  bool _busy = false;

  @override
  void initState() {
    super.initState();
    if (widget.open case final folder?) WidgetsBinding.instance.addPostFrameCallback((_) => _open(folder));
  }

  Future<void> _choose({required bool create}) async {
    final folder = await getDirectoryPath(canCreateDirectories: create);
    if (folder != null && mounted) await _open(folder, create: create);
  }

  Future<void> _open(String folder, {bool create = false}) async {
    if (_busy) return;
    setState(() {
      _busy = true;
      _failure = null;
    });
    final navigator = Navigator.of(context), project = Project(folder);
    final device = p.equals(folder, _exampleFolder) ? Device.simulated(folder) : Device();
    try {
      if (create) await Project.create(folder);
      await project.open();
      final s = project.settings;
      widget.recents?.add(RecentProject(folder, s.name, s.side, DateTime.now()));
      setState(() => _busy = false);
      await navigator.push(
        MaterialPageRoute<void>(
          builder: (_) =>
              Workspace(project: project, device: device, first: project.canDesign ? WorkStep.measure : WorkStep.model),
        ),
      );
      if (mounted) setState(() => _recent = widget.recents?.read() ?? const []);
    } on OadException catch (e) {
      if (mounted) {
        setState(() {
          _busy = false;
          _failure = e;
        });
      }
    } finally {
      device.dispose();
      project.dispose();
    }
  }

  @override
  Widget build(BuildContext context) {
    final t = context.t;
    return Scaffold(
      body: Center(
        child: SingleChildScrollView(
          padding: const EdgeInsets.all(24),
          child: SizedBox(
            width: 560,
            child: Column(
              children: [
                Text(t.app.title, style: Styles.h1.copyWith(fontSize: 27)),
                const SizedBox(height: 22),
                Row(
                  mainAxisAlignment: MainAxisAlignment.center,
                  children: [
                    Button(t.start.newProject, primary: true, onPressed: _busy ? null : () => _choose(create: true)),
                    const SizedBox(width: 8),
                    Button(t.start.openFolder, onPressed: _busy ? null : () => _choose(create: false)),
                  ],
                ),
                if (_failure case final f?) Padding(padding: const EdgeInsets.only(top: 18), child: FailurePanel(f)),
                if (_recent.isNotEmpty) Padding(padding: const EdgeInsets.only(top: 22), child: _list(t)),
                Padding(padding: const EdgeInsets.only(top: 22), child: _learn(t)),
                const SizedBox(height: 22),
                Text(t.start.onePerSide, style: Styles.hint, textAlign: TextAlign.center),
              ],
            ),
          ),
        ),
      ),
    );
  }

  Widget _learn(Translations t) => Panel(
    title: t.learn.title,
    child: Column(
      children: [
        _row(t.learn.guide, t.learn.guideHint, Button(t.start.open, onPressed: _guide)),
        const Divider(height: 1, color: Tokens.border),
        _row(t.learn.example, t.learn.exampleHint, Button(t.start.open, onPressed: _busy ? null : _example)),
      ],
    ),
  );

  Future<void> _guide() async {
    final messenger = ScaffoldMessenger.of(context), t = context.t;
    try {
      showInSystem(await Guide.write(t.$meta.locale.languageCode));
    } on FileSystemException catch (e) {
      messenger.showSnackBar(SnackBar(content: Text(t.learn.failed(path: e.path ?? ''))));
    }
  }

  String get _exampleFolder =>
      widget.recents?.example ?? p.join(Directory.systemTemp.path, 'openanc-designer', 'example');

  Future<void> _example() async {
    final folder = _exampleFolder, messenger = ScaffoldMessenger.of(context), t = context.t;
    try {
      await Example.copy(folder);
    } on FileSystemException {
      messenger.showSnackBar(SnackBar(content: Text(t.learn.failed(path: folder))));
      return;
    }
    if (mounted) await _open(folder);
  }

  Widget _row(String title, String hint, Widget button) => Padding(
    padding: const EdgeInsets.symmetric(vertical: 9),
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

  Widget _list(Translations t) => Panel(
    title: t.start.recent,
    child: Column(
      children: [
        for (final (i, r) in _recent.indexed) ...[
          if (i > 0) const Divider(height: 1, color: Tokens.border),
          _row(
            r.side.isEmpty ? r.name : '${r.name} · ${sideName(t, r.side)}',
            '${r.folder} · ${_day(t, r.opened)}',
            Button(t.start.open, onPressed: _busy ? null : () => _open(r.folder)),
          ),
        ],
      ],
    ),
  );

  static String _day(Translations t, DateTime at) {
    final now = DateTime.now();
    final days = DateTime(now.year, now.month, now.day).difference(DateTime(at.year, at.month, at.day)).inHours / 24;
    String two(int v) => '$v'.padLeft(2, '0');
    return switch (days.round()) {
      0 => t.start.today(time: '${two(at.hour)}:${two(at.minute)}'),
      1 => t.start.yesterday,
      _ => '${at.year}-${two(at.month)}-${two(at.day)}',
    };
  }
}
