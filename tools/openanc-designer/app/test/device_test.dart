// SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
// SPDX-License-Identifier: Apache-2.0
import 'dart:io';

import 'package:flutter_test/flutter_test.dart';
import 'package:openanc_designer/src/device/check_run.dart';
import 'package:openanc_designer/src/device/device.dart';
import 'package:openanc_designer/src/device/fitting_run.dart';
import 'package:openanc_designer/src/device/protection_run.dart';
import 'package:openanc_designer/src/device/stage_run.dart';
import 'package:openanc_designer/src/project/project.dart';
import 'package:openanc_designer/src/project/response.dart';
import 'package:openanc_designer/src/project/verification.dart';
import 'package:openanc_designer/src/sound/ear_microphone.dart';
import 'package:openanc_designer/src/sound/noise_player.dart';
import 'package:openanc_designer/src/sound/sound_setup.dart';

import 'support.dart';

/// The loudspeaker, switched off.
class _Silence extends _Loudspeaker {
  _Silence(super.device);

  @override
  void say(String line) {}
}

/// The loudspeaker beside the simulated earphone.
class _Loudspeaker extends NoisePlayer {
  _Loudspeaker(this.device, [FakeSound? room]) : room = room ?? FakeSound(), super(FakeSound());

  /// Where the ear simulator is.
  final FakeSound room;

  final Device device;
  int started = 0, stopped = 0;

  void say(String line) => device.run('console', values: {'line': line}).ignore();

  @override
  void start() {
    started++;
    room.playing = true;
    say('noise 4000');
  }

  @override
  void stop() {
    stopped++;
    room.playing = false;
    say('noise 0');
  }

  @override
  void check() {}
}

/// The link to the helper: with one that plays a script, and with the real one on a simulated earphone when
/// tool/test.sh has built it (OAD_TEST_DEVICE).
void main() {
  late Directory folder;
  setUp(() => folder = Directory.systemTemp.createTempSync('oad'));
  tearDown(() => folder.deleteSync(recursive: true));

  /// A helper that does what [body] says, in Python.
  Device scripted(String body) {
    final file = File('${folder.path}/helper.py')
      ..writeAsStringSync(
        'import json, sys\n'
        'def say(**e): print(json.dumps(e), flush=True)\n'
        'def hear(): return sys.stdin.readline()\n$body\n',
      );
    return Device(helper: [python, file.path]);
  }

  const connected =
      "say(event='searching')\nsay(event='found', model='M', firmware='1.2.3', chip='C')\n"
      "say(event='connected', rate_hz=48000, battery=82)\n";

  Matcher failsWith(String code) => throwsA(isA<DeviceException>().having((e) => e.code, 'code', code));

  test('connects, runs a command, reports progress', () async {
    final device = scripted(
      '$connected'
      "hear()\nsay(event='progress', id=1, part='record', done=0.5)\nsay(event='done', id=1, level=1)\nhear()",
    );
    await device.connect(folder.path);
    expect((device.state, device.firmware, device.battery), (DeviceState.connected, '1.2.3', 82));
    final seen = <double>[];
    final result = await device.run(
      'load',
      values: {'design': 1, 'what': 'level1'},
      progress: (_, done) => seen.add(done),
    );
    expect(result['level'], 1);
    expect(seen, [0.5]);
    await device.disconnect();
    expect(device.state, DeviceState.off);
  });

  test('a refused command, then the connection breaks', () async {
    final device = scripted(
      '$connected'
      "hear()\nsay(event='error', id=1, code='busy', detail='d')\n"
      "hear()\nsay(event='error', id=None, code='lost', detail='d')",
    );
    await device.connect(folder.path);
    await expectLater(device.run('off'), failsWith('busy'));
    expect(device.state, DeviceState.connected);
    await expectLater(device.run('off'), failsWith('lost'));
    expect((device.state, device.failure!.code), (DeviceState.off, 'lost'));
    await expectLater(device.run('off'), failsWith('lost'));
  });

  test('no earphone, no helper; then it is there', () async {
    final none = scripted("say(event='error', id=None, code='not_found', detail='d')\nsys.exit(1)");
    await expectLater(none.connect(folder.path), failsWith('not_found'));
    final missing = Device(helper: ['${folder.path}/nothing']);
    await expectLater(missing.connect(folder.path), failsWith('helper'));
    expect(missing.state, DeviceState.off);
    await scripted('${connected}hear()').connect(folder.path);
  });

  final real = Platform.environment['OAD_TEST_DEVICE'];
  test('measures with the simulated earphone', () async {
    File('${folder.path}/project.ini').writeAsStringSync('name = A\nrate_hz = 48000\n');
    final device = Device(helper: real!.split('|'));
    await device.connect(folder.path);
    final sweep = {'fitting': 1, 'seconds': 1, 'repeats': 1, 'level_dbfs': -20};
    final result = await device.run('sweep', values: sweep);
    expect(File(result['wav'] as String).existsSync(), isTrue);
    await expectLater(
      device.run('sweep', values: sweep),
      throwsA(isA<DeviceException>().having((e) => e.code, 'code', 'exists')),
    );
    final long = device.run('noise', values: {'fitting': 2, 'seconds': 15}, progress: (_, _) => device.stop());
    await expectLater(long, throwsA(isA<DeviceException>().having((e) => e.code, 'code', 'cancelled')));
    await device.disconnect();
  }, skip: real == null ? 'OAD_TEST_DEVICE is not set: run tool/test.sh' : null);

  test(
    'a whole fitting with the simulated earphone, twice',
    () async {
      File('${folder.path}/project.ini').writeAsStringSync('name = A\nrate_hz = 48000\n');
      final project = Project(folder.path), device = Device(helper: real!.split('|'));
      final noise = _Loudspeaker(device);
      await project.open();
      await device.connect(folder.path);
      for (var round = 0; round < 2; round++) {
        final run = FittingRun(project, device, 1, noise: noise);
        await run.start();
        expect((run.failure, run.detail), (null, ''));
        expect(run.finished, isTrue);
        expect(project.canDesign, isTrue);
        expect(project.nextFitting, 2);
        run.dispose();
      }
      expect((noise.started, noise.stopped), (2, 2));
      // The first round is put aside whole.
      final aside = [
        for (final f in Directory(project.path('replaced')).listSync(recursive: true).whereType<File>())
          f.uri.pathSegments.last,
      ];
      expect(aside, containsAll(['S1.csv', 'S1.wav', 'R1.csv', 'R1.wav']));

      final stopped = FittingRun(project, device, 2, noise: noise);
      stopped.addListener(() {
        if (stopped.done > 0) stopped.stop();
      });
      await stopped.start();
      expect(stopped.failure, 'cancelled');
      expect(project.nextFitting, 2);
      await device.disconnect();
    },
    skip: real == null ? 'OAD_TEST_DEVICE is not set: run tool/test.sh' : null,
    timeout: const Timeout(Duration(minutes: 4)),
  );

  test(
    'the ear simulator hears a fitting too, and may be repeated alone',
    () async {
      File('${folder.path}/project.ini').writeAsStringSync('name = A\nrate_hz = 48000\n');
      final project = Project(folder.path), device = Device(helper: real!.split('|')), room = FakeSound();
      final noise = _Loudspeaker(device, room);
      await project.open();
      await device.connect(folder.path);
      final ear = EarMicrophone(room, const EarInput('ea', 'USB Audio', 0), null);
      final run = FittingRun(project, device, 1, noise: noise, ear: ear);
      await run.start();
      expect((run.failure, run.detail), (null, ''));
      expect(project.measurements[Path.passive]![1]!.unit, LevelUnit.fullScale);
      expect(noise.started, 1); // at the same time
      run.dispose();

      // Unplugged: the paths of the earphone are kept, the rest is measured when it is back.
      room.unplugged = true;
      final alone = FittingRun(project, device, 2, noise: noise, ear: ear);
      await alone.start();
      expect((alone.failure, alone.states[Path.primary]), ('sound_lost', StageState.done));
      expect(project.measurements[Path.passive]!.keys, [1]);
      final before = File(project.path('measurements', 'R2.csv')).readAsStringSync();
      room.unplugged = false;
      await alone.start();
      expect((alone.failure, alone.detail, alone.finished), (null, '', true));
      expect(project.measurements[Path.passive]!.keys, [1, 2]);
      expect(File(project.path('measurements', 'R2.csv')).readAsStringSync(), before);
      expect(room.listening, isFalse);
      alone.dispose();
      await device.disconnect();
    },
    skip: real == null ? 'OAD_TEST_DEVICE is not set: run tool/test.sh' : null,
    timeout: const Timeout(Duration(minutes: 10)),
  );

  test(
    'a design in the simulated earphone: checked, and stopped when a hand covers it',
    () async {
      final made = makeProject();
      addTearDown(() => made.deleteSync(recursive: true));
      File('${made.path}/design.key')
          .writeAsStringSync('${'OHACP emulator 1'.codeUnits.map((c) => c.toRadixString(16)).join()}\n');
      final project = Project(made.path), device = Device(helper: real!.split('|'));
      await project.open();
      expect((await project.save(), project.missing(1)), (1, 9));
      await device.connect(made.path);
      final noise = _Loudspeaker(device), room = FakeSound();

      final check = CheckRun(project, device, 1, 1, noise: noise);
      await check.start();
      expect((check.failure, check.detail), (null, ''));
      expect(device.loaded, (design: 1, what: checkedLevel));
      final measured = project.checks(1, checkedLevel).single;
      expect(measured.meanDb, lessThan(-5));
      expect(measured.noiseDba, isNotNull);

      expect(measured.ear, isNull);

      // With the ear simulator: here the noise stays as it is, whatever the earphone does.
      final both = CheckRun(
        project,
        device,
        1,
        3,
        noise: _Loudspeaker(device, room),
        ear: EarMicrophone(room, const EarInput('ea', 'USB Audio', 0), null),
      );
      await both.start();
      expect((both.failure, both.detail), (null, ''));
      final heard = project.checks(1, checkedLevel).last;
      expect(heard.fitting, 3);
      expect(heard.ear!.meanDb.abs(), lessThan(0.1));
      expect(heard.ear!.curve.first.$1, 50);

      // Nobody turned the loudspeaker up: nothing of it is kept.
      final weak = CheckRun(project, device, 1, 2, noise: _Silence(device));
      await weak.start();
      expect(weak.failure, 'noise_weak');
      expect(project.checks(1, checkedLevel).length, 2);
      expect(weak.states[CheckStage.load], StageState.waiting);

      final cupped = ProtectionRun(project, device, 1, ProtectionTest.cupped);
      noise.say('noise 1000');
      noise.say('later 3000 speaker 500');
      await cupped.start();
      expect((cupped.failure, cupped.detail), (null, ''));
      expect(cupped.result!.stopped, isTrue);
      expect(cupped.result!.longestMs, inInclusiveRange(20, ProtectionCheck.longestAllowedMs));
      cupped.answer(heard: true);
      expect(project.protection(1, checkedLevel)[ProtectionTest.cupped]!.passes, isFalse);
      noise.say('speaker 100');
      await cupped.again();
      expect((cupped.result!.stopped, cupped.result!.longestMs), (false, 0));
      cupped.answer(heard: false);
      expect(project.protection(1, checkedLevel)[ProtectionTest.cupped]!.passes, isTrue);
      await device.disconnect();
      expect(device.loaded, isNull);
    },
    skip: real == null ? 'OAD_TEST_DEVICE is not set: run tool/test.sh' : null,
    timeout: const Timeout(Duration(minutes: 10)),
  );

  test('the noise is pink, and does not clip', () {
    final x = [for (final v in NoisePlayer.pinkNoise(4).skip(24000)) v / 32768];
    expect(x.map((v) => v.abs()).reduce((a, b) => a > b ? a : b), lessThan(0.95));
    // Power of the differences over a distance: white noise keeps it, pink noise falls by about 3 dB per octave.
    double level(int octave) {
      final step = 1 << octave;
      var sum = 0.0, count = 0;
      for (var i = 0; i + 2 * step <= x.length; i += 2 * step) {
        var d = 0.0;
        for (var k = 0; k < step; k++) {
          d += x[i + k] - x[i + step + k];
        }
        sum += d * d / step;
        count++;
      }
      return sum / count;
    }

    final rise = [for (var o = 2; o < 8; o++) level(o + 1) / level(o)];
    expect(rise.reduce((a, b) => a + b) / rise.length, inInclusiveRange(1.7, 2.3));
  });
}
