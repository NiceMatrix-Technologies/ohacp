// SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
// SPDX-License-Identifier: Apache-2.0
import 'dart:io';

import 'package:flutter_test/flutter_test.dart';
import 'package:openanc_designer/src/advice/advice.dart';
import 'package:openanc_designer/src/advice/advisor.dart';
import 'package:openanc_designer/src/advice/trial.dart';
import 'package:openanc_designer/src/project/project.dart';
import 'package:openanc_designer/src/project/verification.dart';

import 'support.dart';

/// Suggestions are only made when a trial shows that they help.
void main() {
  Outcome outcome(double reduction, double boost) => Outcome(reductionDb: reduction, boostDb: boost, boostHz: 3000);
  const change = Change(Setting.feedforwardSections, {'ff_sections': '6'}, sections: 6);
  TrialAdvice? judge(Outcome before, Outcome after) => TrialAdvice.judge(change, before, after, 3);

  test('when a change is worth it', () {
    expect(judge(outcome(20, 4), outcome(19.5, 2.9))!.forBoost, isTrue);
    expect(judge(outcome(20, 4), outcome(17, 2.9)), isNull, reason: 'costs too much reduction');
    expect(judge(outcome(20, 4), outcome(20.5, 3.4)), isNull, reason: 'still above the limit');
    expect(judge(outcome(20, 2), outcome(23, 2.8))!.forBoost, isFalse);
    expect(judge(outcome(20, 2), outcome(23, 3.2)), isNull, reason: 'passed before, not after');
    expect(judge(outcome(20, 2), outcome(21, 1)), isNull, reason: 'hardly more');
    expect(judge(outcome(18, 2.8), outcome(29, 4.2))!.missesLimit, isTrue, reason: 'much more');
    expect(judge(outcome(18, 2.8), outcome(29, 4.7)), isNull, reason: 'far above the limit');
  });

  test('tries changes out on a copy and suggests what helps', () async {
    final folder = makeProject();
    addTearDown(() => folder.deleteSync(recursive: true));
    final project = Project(folder.path);
    await project.open();
    await project.change({'fb_sections': '0', 'music_sections': '0'});
    final before = File(project.path('project.ini')).readAsStringSync();
    final advisor = Advisor(project);
    addTearDown(advisor.dispose);
    for (var i = 0; i < 600 && advisor.design.whereType<TrialAdvice>().isEmpty; i++) {
      await Future<void>.delayed(const Duration(milliseconds: 100));
    }
    final advice = advisor.design.whereType<TrialAdvice>().first;
    expect(advice.change.setting, Setting.feedback);
    expect(advice.after.reductionDb, greaterThan(advice.before.reductionDb + 2));
    expect(File(project.path('project.ini')).readAsStringSync(), before);

    // Carried out, the project does what the trial said.
    await project.change(advice.change.values);
    final now = Outcome.of(project.result!);
    expect(now.reductionDb, closeTo(advice.after.reductionDb, 0.01));
    expect(now.boostDb, closeTo(advice.after.boostDb, 0.01));
  }, timeout: const Timeout(Duration(minutes: 5)));

  test('after a howl: more gain margin', () async {
    final folder = makeProject();
    addTearDown(() => folder.deleteSync(recursive: true));
    final project = Project(folder.path);
    await project.open();
    await project.save();
    Directory(project.path('verification', '1-$checkedLevel')).createSync(recursive: true);
    const ProtectionCheck(
      longestMs: 240,
      fallsMs: 200,
      stopped: true,
      heard: true,
    ).save(folder.path, 1, checkedLevel, ProtectionTest.cupped);
    final advisor = Advisor(project);
    addTearDown(advisor.dispose);
    for (var i = 0; i < 600 && advisor.verify.isEmpty; i++) {
      await Future<void>.delayed(const Duration(milliseconds: 100));
    }
    final howl = advisor.verify.single as HowlAdvice;
    expect((howl.test, howl.change.db), (ProtectionTest.cupped, 9));
    expect(howl.after, isNotNull);
  }, timeout: const Timeout(Duration(minutes: 5)));
}
