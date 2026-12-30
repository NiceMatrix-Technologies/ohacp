// SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
// SPDX-License-Identifier: Apache-2.0
import 'dart:io';

import 'package:flutter_test/flutter_test.dart';
import 'package:openanc_designer/src/device/device.dart';
import 'package:openanc_designer/src/device/open_ear_run.dart';
import 'package:openanc_designer/src/project/project.dart';
import 'package:openanc_designer/src/project/response.dart';
import 'package:openanc_designer/src/sound/ear_microphone.dart';
import 'package:openanc_designer/src/sound/sound_card.dart';
import 'package:openanc_designer/src/sound/sound_setup.dart';

import 'support.dart';

/// The ear simulator: what is remembered about it, its levels, and what is not accepted.
void main() {
  late Directory folder;
  setUp(() => folder = Directory.systemTemp.createTempSync('oad'));
  tearDown(() => folder.deleteSync(recursive: true));

  const input = EarInput('ea', 'USB Audio', 2);
  Matcher failsWith(String code) => throwsA(isA<DeviceException>().having((e) => e.code, 'code', code));

  test('the sound card is remembered; a damaged file is not a problem', () {
    final file = File('${folder.path}/desk/sound.json'), card = FakeSound();
    final setup = SoundSetup(card, file);
    expect((setup.ear, setup.noise.output), (null, ''));
    final at = DateTime(2026, 12, 29, 9, 12);
    setup.change(input: input, output: (id: '5b', name: 'Box'), calibration: Calibration(94, 0.05, at));
    final again = SoundSetup(card, file);
    expect((again.input!.id, again.input!.name, again.input!.channel), ('ea', 'USB Audio', 2));
    expect((again.noise.output, again.calibration!.at), ('5b', at));
    expect(again.calibration!.fullScalePa, closeTo(20.05, 0.05)); // 94 dB is 1 Pa
    again.change(input: null, output: null);
    expect(SoundSetup(card, file).ear, isNull);
    file.writeAsStringSync('{"input": {"id": 1}}');
    expect(SoundSetup(card, file).input, isNull);
  });

  test('levels at the eardrum, in their unit', () async {
    final card = FakeSound(), csv = '${folder.path}/P1.csv';
    String save(String name) {
      card.save('${folder.path}/$name');
      return '${folder.path}/$name';
    }

    final quiet = save('quiet.wav');
    card.playing = true;
    final loud = save('loud.wav');
    await EarMicrophone(card, input, null).level(loud, quiet, csv);
    final plain = Response.parse(File(csv).readAsStringSync())!;
    expect(plain.unit, LevelUnit.fullScale);
    File(csv).deleteSync();
    await EarMicrophone(card, input, Calibration(94, 1, DateTime.now())).level(loud, quiet, csv);
    final calibrated = Response.parse(File(csv).readAsStringSync())!;
    expect(calibrated.unit, LevelUnit.pascal);
    expect(calibrated.magnitude[200] - plain.magnitude[200], closeTo(94, 0.05));
    File(csv).deleteSync();

    // What does not count leaves no file behind.
    final ear = EarMicrophone(card, input, null);
    await expectLater(ear.level(loud, loud, csv), failsWith('ear_weak'));
    card.noise = 1.5;
    await expectLater(ear.level(save('over.wav'), quiet, csv), failsWith('ear_overload'));
    card.noise = 0;
    await expectLater(ear.level(save('none.wav'), quiet, csv), failsWith('ear_silent'));
    expect([
      for (final f in folder.listSync())
        if (f.path.contains('.csv')) f.path,
    ], isEmpty);
    card.allowed = false;
    await expectLater(ear.open(), failsWith('ear_denied'));
  });

  test('the open ear, from the silence to the file', () async {
    final made = makeProject();
    addTearDown(() => made.deleteSync(recursive: true));
    final project = Project(made.path), card = FakeSound();
    await project.open();
    final before = File(project.path('measurements', 'O.csv')).readAsStringSync();
    final setup = SoundSetup(card, null)..change(input: input, output: null);
    final run = OpenEarRun(project, setup.ear!, setup.noise);
    final seen = <OpenEarStage>{};
    run.addListener(() {
      if (run.done > 0) seen.add(run.states.entries.firstWhere((e) => e.value.name == 'running').key);
    });
    await run.start();
    expect((run.failure, run.detail, run.finished), (null, '', true));
    expect(seen, OpenEarStage.values.toSet());
    expect(project.measurements[Path.open]![1]!.unit, LevelUnit.fullScale);
    expect(File(project.path('replaced', '1/measurements/O.csv')).readAsStringSync(), before);
    expect((card.playing, card.listening), (false, false));

    // The other levels are of another kind: there is no transparency from both together.
    await project.design();
    expect(project.failure!.detail, contains('cannot be compared'));

    final stopped = OpenEarRun(project, setup.ear!, setup.noise);
    stopped.addListener(() {
      if (stopped.done > 0) stopped.stop();
    });
    await stopped.start();
    expect((stopped.failure, project.measurements[Path.open]!.length), ('cancelled', 0));
  }, timeout: const Timeout(Duration(minutes: 2)));

  test('the devices of this computer can be listed', () {
    final all = SoundCard.ofSystem().devices(); // none at all on a machine without sound
    for (final d in [...all.inputs, ...all.outputs]) {
      expect(d.id, isNotEmpty);
      expect(d.name, isNotEmpty);
      expect(d.channels, greaterThan(0));
    }
  });
}
