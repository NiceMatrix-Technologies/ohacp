// SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
// SPDX-License-Identifier: Apache-2.0
import 'dart:convert';
import 'dart:io';

import 'package:flutter/foundation.dart';
import 'package:path/path.dart' as p;

import '../core/design_result.dart';
import '../core/oad.dart';
import 'project_ini.dart';
import 'response.dart';
import 'settings.dart';
import 'verification.dart';

/// What can be measured; the names of the files in measurements/.
enum Path {
  secondary('S'),
  primary('R'),
  passive('P'),
  open('O');

  const Path(this.letter);

  final String letter;

  /// The open ear has no fittings.
  bool get once => this == open;
  String file(int fitting) => once ? 'O.csv' : '$letter$fitting.csv';
}

/// A project folder that is open. Files are the truth: this only holds what was read from them.
class Project extends ChangeNotifier {
  Project(this.folder);

  /// As many fittings as the app asks for; the core takes 1 to 8.
  static const wanted = 5, most = 8;

  final String folder;
  late ProjectSettings settings;

  /// Per path the fittings that are there; null for a file that cannot be read.
  Map<Path, Map<int, Response?>> measurements = {};

  /// Fittings kept although they leak (designer.json).
  Set<int> keptLeaks = {};

  /// Saved designs, oldest first.
  List<int> designs = [];

  DesignResult? result;
  OadException? failure;
  bool designing = false;
  bool _again = false, _closed = false;

  /// Makes a project of a folder that has none: project.ini with usual values, and the key.
  static Future<void> create(String folder) async {
    final file = File(p.join(folder, 'project.ini'));
    if (file.existsSync()) return;
    final name = p.basename(folder).replaceAll(RegExp(r'[*/\\"|#]'), ' ').trim();
    final latin = RegExp('[A-Za-z0-9]').hasMatch(name);
    Directory(p.join(folder, 'measurements')).createSync(recursive: true);
    file.writeAsStringSync(
      'name = ${name.isEmpty ? 'Earphone' : name}\n${latin || name.isEmpty ? '' : 'id = earphone\n'}'
      'rate_hz = 48000\nff_sections = 6\nff_band_hz = 80 2000\nfb_sections = 4\nfb_band_hz = 80 800\n'
      'music_sections = 3\nout_limit_dbfs = -6\nlevel = strong 1.0 1.0\nlevel = medium 0.6 0.6\nlevel = wind 0.3 1.0\n',
      flush: true,
    );
    if (!File(p.join(folder, 'design.key')).existsSync()) await Oad.createKey(folder);
  }

  /// Throws an [OadException] when project.ini cannot be used.
  Future<void> open() async {
    settings = ProjectSettings(await Oad.project(folder));
    readFiles();
  }

  Future<void> createKey() async {
    await Oad.createKey(folder);
    settings = ProjectSettings(await Oad.project(folder));
    _notify();
  }

  String path(String name, [String? more]) => p.join(folder, name, more);

  void readFiles() {
    measurements = {
      for (final path in Path.values)
        path: {
          for (var k = 1; k <= (path.once ? 1 : most); k++)
            if (File(this.path('measurements', path.file(k))).existsSync())
              k: Response.parse(File(this.path('measurements', path.file(k))).readAsStringSync()),
        },
    };
    final designs = Directory(path('designs'));
    this.designs = [
      if (designs.existsSync())
        for (final d in designs.listSync().whereType<Directory>())
          if (File(p.join(d.path, 'report.md')).existsSync()) ?int.tryParse(p.basename(d.path)),
    ]..sort();
    final own = File(path('designer.json'));
    keptLeaks = {
      if (own.existsSync())
        for (final k in (jsonDecode(own.readAsStringSync()) as Map)['kept_leaks'] as List? ?? const []) k as int,
    };
    _notify();
  }

  Map<int, Response> readable(Path path) => {for (final e in measurements[path]!.entries) e.key: ?e.value};

  Leak? get leak => Leak.find(readable(Path.secondary), keptLeaks);

  /// The fitting to measure next: the first that lacks one of the paths every design needs.
  int get nextFitting {
    for (var k = 1; k <= most; k++) {
      if (!measurements[Path.secondary]!.containsKey(k) || !measurements[Path.primary]!.containsKey(k)) return k;
    }
    return most;
  }

  bool get canDesign {
    final s = measurements[Path.secondary]!.keys.toSet(), r = measurements[Path.primary]!.keys.toSet();
    return s.isNotEmpty && setEquals(s, r);
  }

  /// Moves the files of a fitting to a numbered folder in replaced/: it is measured again, and nothing is ever deleted.
  void retire(int fitting, {Set<Path> paths = const {Path.secondary, Path.primary}}) {
    _putAside([
      for (final path in paths) ...[
        p.join('measurements', path.file(fitting)),
        for (final end in const ['.wav', '-quiet.wav'])
          p.join('recordings', '${p.withoutExtension(path.file(fitting))}$end'),
      ],
    ]);
    if (paths.contains(Path.secondary) && keptLeaks.contains(fitting)) _keep({...keptLeaks}..remove(fitting));
    readFiles();
  }

  /// The same with what was measured with a design in the earphone: every file whose name begins so.
  void retireCheck(int design, String what, String begin) {
    final folder = Directory(path('verification', '$design-$what'));
    if (!folder.existsSync()) return;
    _putAside([
      for (final f in folder.listSync().whereType<File>())
        if (p.basename(f.path).startsWith(begin)) p.relative(f.path, from: this.folder),
    ]);
  }

  void _putAside(List<String> names) {
    final files = names.where((f) => File(p.join(folder, f)).existsSync()).toList();
    if (files.isEmpty) return;
    var n = 1;
    while (Directory(path('replaced', '$n')).existsSync()) {
      n++;
    }
    for (final f in files) {
      final to = File(p.join(folder, 'replaced', '$n', f));
      to.parent.createSync(recursive: true);
      File(p.join(folder, f)).renameSync(to.path);
    }
  }

  /// Transparency also needs the open ear, and the level in the ear for every fitting.
  bool get canDesignTransparency =>
      canDesign &&
      measurements[Path.open]!.isNotEmpty &&
      measurements[Path.secondary]!.keys.every(measurements[Path.passive]!.containsKey);

  /// The earphone does not know the binding any more: the next connection binds again.
  void forgetBinding() {
    final file = File(path('device.json'));
    if (file.existsSync()) file.deleteSync();
  }

  void keepLeak(int fitting) {
    _keep({...keptLeaks, fitting});
    _notify();
  }

  void _keep(Set<int> leaks) {
    keptLeaks = leaks;
    File(path('designer.json')).writeAsStringSync('${jsonEncode({'kept_leaks': leaks.toList()..sort()})}\n');
  }

  /// Changes project.ini, then designs again unless only words were changed.
  Future<void> change(Map<String, String> values, {bool redesign = true}) =>
      _write((ini) => values.forEach(ini.set), redesign);

  Future<void> setLevels(List<Level> levels) =>
      _write((ini) => ini.setAll('level', [for (final l in levels) '${l.name} ${l.ff} ${l.fb}']), true);

  Future<void> _write(void Function(ProjectIni) edit, bool redesign) async {
    final file = File(path('project.ini'));
    final before = file.readAsStringSync();
    final ini = ProjectIni(before);
    edit(ini);
    file.writeAsStringSync(ini.text, flush: true);
    try {
      settings = ProjectSettings(await Oad.project(folder));
    } on OadException catch (e) {
      file.writeAsStringSync(before, flush: true);
      failure = e;
      _notify();
      rethrow;
    }
    _notify();
    if (redesign && canDesign) await design();
  }

  /// Calculates a preview. Asked again meanwhile, it runs once more with the newest settings.
  Future<void> design() async {
    if (designing) {
      _again = true;
      return;
    }
    designing = true;
    _notify();
    do {
      _again = false;
      await _run(false);
    } while (_again && !_closed);
    designing = false;
    _notify();
  }

  /// Designs once more and keeps it as a version; returns its number, null when it failed.
  Future<int?> save() async {
    if (designing) return null;
    designing = true;
    _notify();
    await _run(true);
    designing = false;
    readFiles();
    return failure == null ? result?.design : null;
  }

  Future<void> _run(bool save) async {
    try {
      result = DesignResult(await Oad.design(folder, save: save));
      failure = null;
    } on OadException catch (e) {
      result = null;
      failure = e;
    }
  }

  List<FittingCheck> checks(int design, String what) => FittingCheck.load(folder, design, what);

  Map<ProtectionTest, ProtectionCheck> protection(int design, String what) =>
      ProtectionCheck.load(folder, design, what);

  List<FittingCheck> passedChecks(int design) => [
    for (final c in checks(design, checkedLevel))
      if (c.passes(settings) ?? false) c,
  ];

  /// How many fittings and protection tests a design still has to pass before it may go into production.
  int missing(int design) {
    final tests = protection(design, checkedLevel).values.where((c) => c.passes).length;
    return (wanted - passedChecks(design).length).clamp(0, wanted) + ProtectionTest.values.length - tests;
  }

  /// Predicted mean change of a saved design at a level (prediction.csv): (Hz, dB).
  List<(double, double)> prediction(int design, String level) {
    final file = File(p.join(folder, 'designs', '$design', 'prediction.csv'));
    if (!file.existsSync()) return const [];
    final rows = [
      for (final line in file.readAsLinesSync())
        if (line.isNotEmpty && !line.startsWith('#')) line.split(','),
    ];
    if (rows.isEmpty) return const [];
    final columns = [
      for (var c = 1; c < rows.first.length; c++)
        if (RegExp('^${RegExp.escape(level)}_fitting\\d+\$').hasMatch(rows.first[c])) c,
    ];
    if (columns.isEmpty) return const [];
    return [
      for (final r in rows.skip(1))
        (double.parse(r[0]), columns.map((c) => double.parse(r[c])).reduce((a, b) => a + b) / columns.length),
    ];
  }

  void _notify() {
    if (!_closed) notifyListeners();
  }

  @override
  void dispose() {
    _closed = true;
    super.dispose();
  }
}
