// SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
// SPDX-License-Identifier: Apache-2.0
import 'dart:io';
import 'dart:math' as math;

import 'package:flutter_test/flutter_test.dart';
import 'package:openanc_designer/src/project/import_file.dart';
import 'package:openanc_designer/src/project/project.dart';

import 'support.dart';

/// Files of other software: where they go by their name, what is refused, and that a design can be made of them.
void main() {
  late Directory folder;
  late Project project;
  setUp(() async {
    folder = makeProject();
    project = Project(folder.path);
    await project.open();
  });
  tearDown(() => folder.deleteSync(recursive: true));

  /// A gain of 0.5 with a delay, as decibels and degrees.
  String table(String name, {double from = 20, double to = 20000, double delayUs = 60, bool phase = true}) {
    final out = StringBuffer(phase ? 'Freq(Hz) dB Phase(deg)\n' : 'Freq(Hz) dB\n');
    for (var i = 0; i < 300; i++) {
      final f = from * math.pow(to / from, i / 299), a = -360 * f * delayUs * 1e-6;
      out.writeln('$f -6.0${phase ? ' ${(a + 180) % 360 - 180}' : ''}');
    }
    final file = File('${folder.path}/from elsewhere/$name')..parent.createSync(recursive: true);
    file.writeAsStringSync('$out');
    return file.path;
  }

  test('names tell what a file is', () async {
    final all = <ImportFile>[];
    Future<void> look(String file) async => all.add(await ImportFile.look(file, project, all));
    await look(table('S2.txt'));
    await look(table('r3 left.frd'));
    await look(table('P7.txt', phase: false));
    await look(table('O.txt', phase: false));
    await look(table('sweep.txt')); // a word, not S
    await look(table('worn.txt', phase: false));
    writeWav(
      '${folder.path}/from elsewhere/take.wav',
      [for (var i = 0; i < 480000; i++) math.sin(i * i / 9e5)],
      [
        for (var i = 0; i < 480000; i++) 0.5 * math.sin(math.pow(math.max(0, i - 3), 2) / 9e5),
      ],
    );
    await look('${folder.path}/from elsewhere/take.wav');
    expect(
      [for (final f in all) (f.path, f.fitting)],
      [
        (Path.secondary, 2),
        (Path.primary, 3),
        (Path.passive, 7),
        (Path.open, 1),
        (Path.secondary, 4), // 1 to 3 are there
        (Path.passive, 4),
        (Path.primary, 4),
      ],
    );
    expect([for (final f in all) f.problem(project, all)], everyElement(isNull));
    expect([for (final f in all) f.replaces(project)], [true, true, false, true, false, false, false]);
    expect((all.last.recording, all.last.rateHz, all.last.seconds), (true, 48000, 10));
    expect(all.last.uses, [Path.secondary, Path.primary]);
  });

  test('what cannot be used is told', () async {
    Future<ImportProblem?> problem(String file, [Path? path]) async {
      final f = await ImportFile.look(file, project, const []);
      if (path != null) f.path = path;
      return f.problem(project, [f]);
    }

    expect(await problem(table('S1.txt')), isNull);
    expect(await problem(table('S1.txt', phase: false)), ImportProblem.noPhase);
    expect(await problem(table('S1.txt', to: 10000)), ImportProblem.range);
    expect(await problem(table('S1.txt', delayUs: -60)), ImportProblem.backwards);
    expect(await problem(table('S1.txt', delayUs: -60), Path.passive), isNull); // only its level counts
    final letter = File('${folder.path}/S1.txt')..writeAsStringSync('Dear Sir\n');
    expect(await problem(letter.path), ImportProblem.unreadable);
    final a = await ImportFile.look(table('S1.txt'), project, const []);
    final b = await ImportFile.look(table('S1 again.txt'), project, [a]);
    expect((a.problem(project, [a, b]), b.problem(project, [a, b])), (null, ImportProblem.twice));
    b.fitting = 2;
    expect(b.problem(project, [a, b]), isNull);
    expect(b.meanings, Meaning.values);
    await b.read(Meaning.level);
    expect(b.problem(project, [a, b]), ImportProblem.noPhase);
  });

  test('takes a file over: the old one is put aside, the original stays', () async {
    final old = File(project.path('measurements', 'S1.csv')).readAsStringSync(), from = table('S1.txt');
    for (var i = 0; i < 2; i++) {
      final f = await ImportFile.look(from, project, const []);
      await f.into(project);
    }
    project.readFiles();
    expect(project.measurements[Path.secondary]![1]!.magnitude.first, closeTo(-6, 0.01));
    expect(File(project.path('replaced', '1/measurements/S1.csv')).readAsStringSync(), old);
    final kept = [for (final f in Directory(project.path('imported')).listSync()) f.uri.pathSegments.last];
    expect(kept, unorderedEquals(['S1-S1.txt', 'S1-2-S1.txt']));
    expect(File(project.path('imported', 'S1-S1.txt')).readAsStringSync(), File(from).readAsStringSync());
    expect(project.canDesign, isTrue);
  });
}
