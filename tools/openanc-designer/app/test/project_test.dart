// SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
// SPDX-License-Identifier: Apache-2.0
import 'dart:convert';
import 'dart:io';

import 'package:flutter_test/flutter_test.dart';
import 'package:openanc_designer/src/core/oad.dart';
import 'package:openanc_designer/src/project/production.dart';
import 'package:openanc_designer/src/project/project.dart';
import 'package:openanc_designer/src/project/recents.dart';
import 'package:openanc_designer/src/project/settings.dart';
import 'package:openanc_designer/src/project/verification.dart';
import 'package:path/path.dart' as p;

import 'support.dart';

/// The app's model on the real core, compiled by hook/build.dart.
void main() {
  late Directory folder;
  late Project project;

  setUp(() async {
    folder = makeProject();
    project = Project(folder.path);
    await project.open();
  });
  tearDown(() => folder.deleteSync(recursive: true));

  test('opens a project', () {
    expect(project.settings.name, 'Test Earphone');
    expect(project.settings.side, 'right');
    expect([for (final l in project.settings.levels) l.name], ['strong', 'medium', 'wind']);
    expect(project.measurements[Path.secondary]!.keys, [1, 2, 3]);
    expect(project.measurements[Path.open]!.keys, [1]);
    expect(project.nextFitting, 4);
    expect(project.canDesign, isTrue);
  });

  test('designs, changes the settings, saves versions', () async {
    await project.design();
    expect(project.failure, isNull);
    final r = project.result!;
    expect(r.design, isNull);
    expect((r.fittings, r.levels.length), (3, 3));
    expect(r.levels.first.sections, [6, 4, 4]);
    expect(r.levels.first.total.first.length, r.frequencies.length);
    expect(r.levels.first.phaseMargin, greaterThanOrEqualTo(30));
    expect(Directory(p.join(folder.path, 'designs')).existsSync(), isFalse, reason: 'a preview leaves nothing behind');

    await project.change({'ff_sections': '4'});
    expect(project.settings.ffSections, 4);
    expect(project.result!.levels.first.sections.first, 4);

    expect(await project.save(), 1);
    expect(await project.save(), 2);
    expect(project.designs, [1, 2]);
    final predicted = project.prediction(2, 'strong');
    expect(predicted.length, r.frequencies.length);
    final at = predicted.indexWhere((e) => e.$1 > 300);
    final now = project.result!.levels.first.total;
    final debug = File(project.path('designs', '1/anc_test_earphone.h')).readAsStringSync();
    final checks = [for (var k = 1; k <= 5; k++) FittingCheck(k, const [], -20.0 - k, 1.0 + k / 10, 3000, 1)];
    final production = productionHeader(debug, checks, DateTime.utc(2027, 1, 2))!;
    expect(debug, contains('#error'));
    expect(production, isNot(contains('#error')));
    expect(production, isNot(contains('DEV_MODE')));
    expect(production, contains('2027-01-02'));
    expect(debug, isNot(contains('\r')), reason: 'the same bytes on every system');
    expect(productionHeader(debug.replaceAll('\n', '\r\n'), checks, DateTime.utc(2027, 1, 2)), production);
    expect(production, contains('-23.0 dB on average'));
    expect(production, contains('largest amplification 1.5 dB'));
    String parameters(String header) => header.substring(header.indexOf('#define OHACP_ANC_TEST_EARPHONE_DESIGN'));
    expect(parameters(production), parameters(debug));
    expect(productionHeader(production, checks, DateTime.now()), isNull);
    expect(productionHeader(debug, const [], DateTime.now()), isNull);
    expect(predicted[at].$2, closeTo(now.map((l) => l[at]).reduce((a, b) => a + b) / 3, 0.01));
  }, timeout: const Timeout(Duration(minutes: 5)));

  test('refuses a setting the core does not take, and keeps the file', () async {
    final before = File(project.path('project.ini')).readAsStringSync();
    await expectLater(
      project.change({'ff_sections': '9'}),
      throwsA(isA<OadException>().having((e) => e.stage, 'stage', OadStage.project)),
    );
    expect(File(project.path('project.ini')).readAsStringSync(), before);
  });

  test('says which step failed', () async {
    File(project.path('measurements', 'S2.csv')).writeAsStringSync('damaged');
    project.readFiles();
    expect(project.measurements[Path.secondary]![2], isNull);
    await project.design();
    expect(project.result, isNull);
    expect(project.failure!.stage, OadStage.measurements);
    expect(project.failure!.detail, contains('S2.csv'));
  });

  test('reads checks of a design', () {
    final to = Directory(project.path('verification', '1-level1'))..createSync(recursive: true);
    File(p.join(to.path, '1-noise.json')).writeAsStringSync(
      jsonEncode({
        'curve': [
          [100, -20],
          [200, -22],
        ],
        'mean_db': -21,
        'boost_db': 1.5,
        'boost_hz': 3000,
      }),
    );
    expect(project.checks(1, 'level1').single.passes(project.settings), isNull, reason: 'the noise is missing');
    File(p.join(to.path, '1-quiet.json')).writeAsStringSync('{"noise_dba": 2.5}');
    expect(project.checks(1, 'level1').single.passes(project.settings), isFalse);
    File(p.join(to.path, '1-quiet.json')).writeAsStringSync('{"noise_dba": 1.5}');
    expect(project.checks(1, 'level1').single.passes(project.settings), isTrue);
  });

  test('a new project can be used at once', () async {
    final empty = Directory(p.join(folder.path, 'NM-Buds 左耳'))..createSync();
    await Project.create(empty.path);
    final made = Project(empty.path);
    await made.open();
    expect((made.settings.name, made.settings.id, made.settings.hasKey), ('NM-Buds 左耳', 'nm_buds', true));
    expect((made.nextFitting, made.canDesign), (1, false));
    expect(made.designs, isEmpty);
    final ini = File(made.path('project.ini')).readAsStringSync();
    await Project.create(empty.path);
    expect(File(made.path('project.ini')).readAsStringSync(), ini, reason: 'an existing one is left alone');

    final chinese = Directory(p.join(folder.path, '耳机'))..createSync();
    await Project.create(chinese.path);
    await (Project(chinese.path)).open();
  });

  test('levels and words change without touching the rest', () async {
    await project.change({'name': '新耳机', 'id': 'new'}, redesign: false);
    expect((project.settings.name, project.result), ('新耳机', null));
    await project.setLevels(const [Level('strong', 1, 0.5), Level('level1', 0.25, 0)]);
    expect([for (final l in project.settings.levels) (l.name, l.ff, l.fb)], [('strong', 1, 0.5), ('level1', 0.25, 0)]);
    expect(File(project.path('project.ini')).readAsStringSync(), startsWith('# synthetic earphone\n'));
  }, timeout: const Timeout(Duration(minutes: 3)));

  test('a fitting that is measured again is put aside', () {
    project
      ..keepLeak(2)
      ..retire(2);
    expect(project.measurements[Path.secondary]!.keys, [1, 3]);
    expect(project.measurements[Path.passive]!.keys, [1, 2, 3]);
    expect(project.nextFitting, 2);
    expect(project.keptLeaks, isEmpty);
    expect(File(project.path('replaced', '1/measurements/R2.csv')).existsSync(), isTrue);
    project.retire(3, paths: {Path.primary});
    expect(File(project.path('replaced', '2/measurements/R3.csv')).existsSync(), isTrue);
  });

  test('the last projects', () {
    final recents = Recents(File(p.join(folder.path, 'app', 'recent.json')));
    expect(recents.read(), isEmpty);
    final other = Directory(p.join(folder.path, 'b'))..createSync();
    File(p.join(other.path, 'project.ini')).writeAsStringSync('');
    final at = DateTime(2026, 12, 28, 21);
    recents
      ..add(RecentProject(folder.path, 'A', 'left', at))
      ..add(RecentProject(other.path, 'B', '', at))
      ..add(RecentProject(folder.path, 'A2', 'right', at));
    expect([for (final r in recents.read()) (r.name, r.side)], [('A2', 'right'), ('B', '')]);
    other.deleteSync(recursive: true);
    expect(recents.read().single.opened, at);
    recents.file.writeAsStringSync('damaged');
    expect(recents.read(), isEmpty);
  });
}
