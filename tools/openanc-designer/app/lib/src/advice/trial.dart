// SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
// SPDX-License-Identifier: Apache-2.0
import 'dart:io';

import 'package:path/path.dart' as p;

import '../core/design_result.dart';
import '../core/oad.dart';
import '../project/project.dart';
import '../project/project_ini.dart';

/// What level 1 of a design is predicted to do, in the numbers that decide whether it passes.
class Outcome {
  const Outcome({required this.reductionDb, required this.boostDb, required this.boostHz, this.macPerSecond = 0});

  factory Outcome.of(DesignResult r) => Outcome._over(r, r.levels.first.total);

  /// Only the fitting at place [k].
  factory Outcome.fitting(DesignResult r, int k) => Outcome._over(r, [r.levels.first.total[k]]);

  factory Outcome._over(DesignResult r, List<List<double>> fittings) {
    var sum = 0.0, count = 0, boost = 0.0, at = 0.0;
    for (final fitting in fittings) {
      for (final (i, f) in r.frequencies.indexed) {
        if (f >= 100 && f <= 1000) {
          sum -= fitting[i];
          count++;
        }
        if (f >= 40 && f <= 10000 && fitting[i] > boost) {
          boost = fitting[i];
          at = f;
        }
      }
    }
    return Outcome(
      reductionDb: count == 0 ? 0 : sum / count,
      boostDb: boost,
      boostHz: at,
      macPerSecond: r.macPerSecond,
    );
  }

  /// Mean from 100 Hz to 1 kHz over the fittings, and the largest amplification in any of them.
  final double reductionDb, boostDb, boostHz;
  final double macPerSecond;
}

/// Designs a copy of the project with other settings, and leaves the project itself alone. Null when there is
/// no usable filter.
Future<Outcome?> tryOut(Project project, Map<String, String> changes) async {
  final folder = Directory.systemTemp.createTempSync('oad-trial');
  try {
    final ini = ProjectIni(File(project.path('project.ini')).readAsStringSync());
    changes.forEach(ini.set);
    ini.set('transparency_sections', '0'); // not asked here, and it takes time
    File(p.join(folder.path, 'project.ini')).writeAsStringSync(ini.text);
    final to = Directory(p.join(folder.path, 'measurements'))..createSync();
    for (final path in [Path.primary, Path.secondary]) {
      for (final fitting in project.measurements[path]!.keys) {
        final name = path.file(fitting);
        File(project.path('measurements', name)).copySync(p.join(to.path, name));
      }
    }
    return Outcome.of(DesignResult(await Oad.design(folder.path)));
  } on OadException {
    return null;
  } on FileSystemException {
    return null; // a measurement is being replaced
  } finally {
    folder.deleteSync(recursive: true);
  }
}
