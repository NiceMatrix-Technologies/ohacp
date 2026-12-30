// SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
// SPDX-License-Identifier: Apache-2.0
import 'dart:io';

import 'package:path/path.dart' as p;

import '../core/oad.dart';
import 'project.dart';

/// What the columns of a table are; the order is that of oad_columns_t.
enum Meaning { complex, polar, level }

/// Why a file cannot be used as chosen.
enum ImportProblem { unreadable, range, noPhase, backwards, twice }

/// A file of other measuring software that may become one of measurements/.
class ImportFile {
  ImportFile._(this.file, this.path, this.fitting);

  final String file;

  /// What it is used as.
  Path path;
  int fitting;

  Meaning? meaning;
  bool recording = false;
  int columns = 0, rateHz = 0;
  double seconds = 0, coherence = 0, delayUs = 0;
  (double, double)? covers;

  String get name => p.basename(file);

  /// A phase that runs so far the other way is of the other sign convention; the loop would not be stable.
  static const mostAheadUs = 20.0;

  /// Recognizes names like S1.csv, r2.wav and O.txt; other files get the first place that is free.
  static Future<ImportFile> look(String file, Project project, Iterable<ImportFile> others) async {
    final name = RegExp(r'^([rspo])([1-8])?(?![a-z0-9])', caseSensitive: false).firstMatch(p.basename(file));
    final path = Path.values.where((v) => v.letter == name?[1]?.toUpperCase()).firstOrNull;
    final f = ImportFile._(file, path ?? Path.secondary, int.tryParse(name?[2] ?? '') ?? 0);
    await f.read();
    if (path == null) f.path = f.recording ? Path.primary : (f.hasPhase ? Path.secondary : Path.passive);
    if (f.fitting == 0) f.fitting = f._free(project, others);
    return f;
  }

  int _free(Project project, Iterable<ImportFile> others) {
    if (path.once) return 1;
    for (var k = 1; k <= Project.most; k++) {
      final taken = project.measurements[path]!.containsKey(k) || others.any((o) => o.path == path && o.fitting == k);
      if (!taken) return k;
    }
    return 1;
  }

  /// Reads it again when its columns are to mean something else.
  Future<void> read([Meaning? as]) async {
    try {
      final j = await Oad.look(file, as?.index ?? -1);
      double number(String key) => (j[key] as num? ?? 0).toDouble();
      recording = j['recording'] as bool;
      rateHz = number('rate_hz').round();
      seconds = number('seconds');
      coherence = number('coherence');
      delayUs = number('delay_us');
      columns = number('columns').round();
      meaning = recording ? null : Meaning.values.byName(j['meaning'] as String);
      final [lo, hi] = j['covers_hz'] as List;
      covers = ((lo as num).toDouble(), (hi as num).toDouble());
    } on OadException {
      covers = null;
    }
  }

  bool get hasPhase => recording || (meaning != null && meaning != Meaning.level);

  /// What it can be used as: two channels are a path.
  List<Path> get uses => recording ? const [Path.secondary, Path.primary] : Path.values;

  List<Meaning> get meanings => columns >= 3 ? Meaning.values : const [Meaning.level];

  ImportProblem? problem(Project project, Iterable<ImportFile> all) {
    final covers = this.covers;
    final (lo, hi) = project.settings.grid;
    if (covers == null) return ImportProblem.unreadable;
    if ((path == Path.secondary || path == Path.primary) && !hasPhase) return ImportProblem.noPhase;
    if (covers.$1 > lo * 1.01 || covers.$2 < hi * 0.99) return ImportProblem.range;
    if (path == Path.secondary && delayUs < -mostAheadUs) return ImportProblem.backwards;
    final same = all.where((o) => o.path == path && (path.once || o.fitting == fitting));
    return identical(same.first, this) ? null : ImportProblem.twice;
  }

  bool replaces(Project project) => project.measurements[path]!.containsKey(path.once ? 1 : fitting);

  /// Puts a copy into imported/ and makes the measurement file from it. What was there is put aside.
  Future<void> into(Project project) async {
    final target = path.file(fitting), k = path.once ? 1 : fitting;
    project.retire(k, paths: {path});
    final folder = Directory(project.path('imported'))..createSync(recursive: true);
    var copy = File(p.join(folder.path, '${p.withoutExtension(target)}-$name'));
    for (var n = 2; copy.existsSync(); n++) {
      copy = File(p.join(folder.path, '${p.withoutExtension(target)}-$n-$name'));
    }
    File(file).copySync(copy.path);
    final csv = File(project.path('measurements', target))..parent.createSync(recursive: true);
    await Oad.import(copy.path, meaning?.index ?? -1, csv.path);
  }
}
