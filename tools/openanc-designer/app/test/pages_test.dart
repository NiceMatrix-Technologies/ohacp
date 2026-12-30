// SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
// SPDX-License-Identifier: Apache-2.0
import 'dart:async';
import 'dart:io';
import 'dart:math' as math;
import 'dart:ui' as ui;

import 'package:flutter/rendering.dart';
import 'package:flutter/services.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:material_ui/material_ui.dart';
import 'package:openanc_designer/i18n/strings.g.dart';
import 'package:openanc_designer/src/advice/advice.dart';
import 'package:openanc_designer/src/advice/trial.dart';
import 'package:openanc_designer/src/app.dart';
import 'package:openanc_designer/src/device/check_run.dart';
import 'package:openanc_designer/src/device/device.dart';
import 'package:openanc_designer/src/device/fitting_run.dart';
import 'package:openanc_designer/src/device/open_ear_run.dart';
import 'package:openanc_designer/src/device/protection_run.dart';
import 'package:openanc_designer/src/device/stage_run.dart';
import 'package:openanc_designer/src/pages/advice_strip.dart';
import 'package:openanc_designer/src/pages/band_dialog.dart';
import 'package:openanc_designer/src/pages/check_dialog.dart';
import 'package:openanc_designer/src/pages/connect_dialog.dart';
import 'package:openanc_designer/src/pages/import_dialog.dart';
import 'package:openanc_designer/src/pages/level_dialog.dart';
import 'package:openanc_designer/src/pages/measure_dialog.dart';
import 'package:openanc_designer/src/pages/open_ear_dialog.dart';
import 'package:openanc_designer/src/pages/protection_dialog.dart';
import 'package:openanc_designer/src/pages/sound_dialog.dart';
import 'package:openanc_designer/src/pages/start_page.dart';
import 'package:openanc_designer/src/pages/workspace.dart';
import 'package:openanc_designer/src/project/import_file.dart';
import 'package:openanc_designer/src/project/project.dart';
import 'package:openanc_designer/src/project/recents.dart';
import 'package:openanc_designer/src/project/verification.dart';
import 'package:openanc_designer/src/sound/ear_microphone.dart';
import 'package:openanc_designer/src/sound/sound_setup.dart';

import 'support.dart';

/// A device that stays where the test puts it.
class _Device extends Device {
  _Device() : super(helper: const ['none']);

  void put(DeviceState s, {String model = '', DeviceException? problem}) {
    this.model = model;
    firmware = '1.0.94';
    battery = 82;
    failure = problem;
    state = s;
    notifyListeners();
  }

  @override
  Future<void> connect(String project) => Completer<void>().future;
}

const _normal = Size(1180, 732), _smallest = Size(1024, 686);

/// Every page in both languages, in the default window and in the smallest: nothing may overflow. With SHOTS
/// set they are also saved as pictures. Uses the fonts of macOS.
void main() {
  final shots = Platform.environment['SHOTS'];

  // Text of real width: the test font of Flutter is much wider.
  const fonts = [
    ('Inter', '/System/Library/Fonts/SFNS.ttf'),
    ('.AppleSystemUIFont', '/System/Library/Fonts/SFNS.ttf'), // else the test font, which has some Chinese
    ('PingFang SC', '/System/Library/Fonts/Hiragino Sans GB.ttc'),
    ('Menlo', '/System/Library/Fonts/Menlo.ttc'),
  ];
  final noFonts = fonts.any((f) => !File(f.$2).existsSync());

  late Directory folder;
  late Project project;
  late _Device device;
  late SoundSetup sound;
  late GlobalKey picture;

  setUpAll(() async {
    if (noFonts) return;
    for (final (family, file) in fonts) {
      final data = File(file).readAsBytesSync();
      await (FontLoader(family)..addFont(Future.value(ByteData.sublistView(data)))).load();
    }
  });
  setUp(() {
    folder = makeProject();
    device = _Device();
    sound = SoundSetup(FakeSound(), null);
  });
  tearDown(() => folder.deleteSync(recursive: true));

  /// The provider of the texts keeps the tree below it: a page with a state of its own needs a new key.
  Future<void> show(WidgetTester tester, AppLocale locale, Size size, Widget home) async {
    LocaleSettings.setLocaleSync(locale);
    tester.view
      ..physicalSize = size * 2
      ..devicePixelRatio = 2;
    addTearDown(tester.view.reset);
    picture = GlobalKey();
    await tester.pumpWidget(
      RepaintBoundary(
        key: picture,
        child: DesignerApp(home: home),
      ),
    );
    await tester.pump(const Duration(milliseconds: 400));
  }

  /// The design runs in another isolate, in real time; pump() lets its result in.
  Future<void> settle(WidgetTester tester) async {
    for (var i = 0; project.designing && i < 1200; i++) {
      await tester.runAsync(() => Future<void>.delayed(const Duration(milliseconds: 50)));
      await tester.pump();
    }
    expect(project.designing, isFalse);
    await tester.pump(const Duration(milliseconds: 400));
  }

  /// Waits for something that another isolate has to answer first.
  Future<void> until(WidgetTester tester, bool Function() there) async {
    for (var i = 0; !there() && i < 200; i++) {
      await tester.runAsync(() => Future<void>.delayed(const Duration(milliseconds: 50)));
      await tester.pump();
    }
    expect(there(), isTrue, reason: '${tester.allWidgets.whereType<Text>().map((w) => w.data).toList()}');
  }

  Future<void> check(WidgetTester tester, String name) async {
    expect(tester.takeException(), isNull, reason: name);
    if (shots == null) return;
    await tester.runAsync(() async {
      final image = await (picture.currentContext!.findRenderObject()! as RenderRepaintBoundary).toImage(pixelRatio: 2);
      final png = await image.toByteData(format: ui.ImageByteFormat.png);
      File('$shots/$name.png')
        ..parent.createSync(recursive: true)
        ..writeAsBytesSync(png!.buffer.asUint8List());
    });
  }

  Widget workspace(WorkStep step) => Workspace(
    key: UniqueKey(),
    project: project,
    device: device,
    sound: sound,
    first: step,
    trials: false,
  );

  Future<void> open(WidgetTester tester, {bool save = false}) => tester.runAsync(() async {
    project = Project(folder.path);
    await project.open();
    if (save) await project.save();
  });

  testWidgets(
    'the steps',
    (tester) async {
      await open(tester, save: true);
      for (final locale in AppLocale.values) {
        for (final (size, label) in [(_normal, 'normal'), (_smallest, 'smallest')]) {
          for (final step in WorkStep.values) {
            await show(tester, locale, size, workspace(step));
            await settle(tester);
            await check(tester, '${step.name}-${locale.languageCode}-$label');
            if (step != WorkStep.design) continue;
            for (final tab in [
              locale.translations.design.feedback,
              locale.translations.design.music,
              locale.translations.design.transparency,
            ]) {
              await tester.tap(find.text(tab).first);
              await tester.pump(const Duration(milliseconds: 400));
              await check(tester, 'design-$tab-${locale.languageCode}-$label');
            }
          }
        }
      }
    },
    skip: noFonts,
    timeout: const Timeout(Duration(minutes: 10)),
  );

  testWidgets('without measurements, and with a damaged one', (tester) async {
    await open(tester);
    File(project.path('measurements', 'S2.csv')).writeAsStringSync('damaged');
    File(project.path('measurements', 'P3.csv')).deleteSync();
    project.readFiles();
    for (final locale in AppLocale.values) {
      final t = locale.translations;
      await show(tester, locale, _smallest, workspace(WorkStep.measure));
      await settle(tester);
      await check(tester, 'measure-${locale.languageCode}-damaged');
      expect(find.text(t.measure.damaged(file: 'S2.csv')), findsOneWidget);
      await show(tester, locale, _smallest, workspace(WorkStep.design));
      await settle(tester);
      await check(tester, 'design-${locale.languageCode}-damaged');
      final save = find.widgetWithText(FilledButton, t.design.save);
      expect(tester.widget<FilledButton>(save).onPressed, isNull);
      await tester.tap(find.text(t.design.transparency).first);
      await tester.pump(const Duration(milliseconds: 400));
      expect(find.text(t.design.needTitle), findsOneWidget);
      await check(tester, 'transparency-${locale.languageCode}-missing');
    }
    Directory(project.path('measurements')).deleteSync(recursive: true);
    project.readFiles();
    await show(tester, AppLocale.zh, _smallest, workspace(WorkStep.measure));
    await check(tester, 'measure-zh-empty');
  }, skip: noFonts);

  testWidgets('the start page', (tester) async {
    final recents = Recents(File('${folder.path}/recent.json'))
      ..add(RecentProject(folder.path, 'NM-Buds', 'left', DateTime.now()));
    for (final locale in AppLocale.values) {
      await show(tester, locale, _smallest, StartPage(key: UniqueKey(), recents: recents));
      expect(find.text(locale.translations.start.open), findsNWidgets(3)); // the project, the guide, the example
      await check(tester, 'start-${locale.languageCode}');
    }
    await show(tester, AppLocale.zh, _smallest, StartPage(key: UniqueKey(), open: '${folder.path}/nothing'));
    await until(tester, () => find.text(AppLocale.zh.translations.error.project).evaluate().isNotEmpty);
    await check(tester, 'start-zh-failed');
  }, skip: noFonts);

  testWidgets('a design that was measured, and the production export', (tester) async {
    await open(tester, save: true);
    void measured(int fitting, {double mean = -28}) {
      final curve = [
        for (final (i, f) in [50, 100, 200, 500, 1000, 2000, 4000, 10000].indexed)
          [f, i > 0 && i < 5 ? mean - 1 + fitting * 0.3 : 1.5],
      ];
      void write(String kind, String json) => File(project.path('verification', '1-$checkedLevel/$fitting-$kind.json'))
        ..parent.createSync(recursive: true)
        ..writeAsStringSync(json);
      write('noise', '{"curve": $curve, "mean_db": $mean, "boost_db": 1.9, "boost_hz": 3100, "outer_db": -30}');
      write('quiet', '{"noise_dba": 1.4, "outer_db": -70}');
    }

    void tested(ProtectionTest test, {double howl = 0, bool heard = false}) => ProtectionCheck(
      longestMs: howl,
      fallsMs: howl / 2,
      stopped: howl > 0,
      heard: heard,
    ).save(project.folder, 1, checkedLevel, test);

    for (var k = 1; k <= 4; k++) {
      measured(k, mean: k == 4 ? -12 : -28);
    }
    tested(ProtectionTest.cupped, howl: 56);
    tested(ProtectionTest.pulled);
    tested(ProtectionTest.impact, howl: 240, heard: true);
    device
      ..put(DeviceState.connected, model: 'NM-Buds')
      ..loaded = (design: 1, what: checkedLevel);
    expect(project.missing(1), 4);
    for (final locale in AppLocale.values) {
      final t = locale.translations;
      for (final (size, label) in [(_normal, 'normal'), (_smallest, 'smallest')]) {
        await show(tester, locale, size, workspace(WorkStep.verify));
        await settle(tester);
        await check(tester, 'verified-${locale.languageCode}-$label');
      }
      expect(find.text(t.verify.measureFitting(number: 5)), findsOneWidget);
      expect(find.text(t.verify.production(count: 4)), findsOneWidget);
      expect(find.text(t.verify.fail), findsOneWidget);
      expect(find.text(t.advice.sentence(title: t.advice.outlierTitle(number: 4, db: 16))), findsOneWidget);
    }
    measured(5);
    measured(6);
    tested(ProtectionTest.impact);
    tested(ProtectionTest.blocked);
    expect(project.missing(1), 0);
    await show(tester, AppLocale.zh, _normal, workspace(WorkStep.verify));
    await settle(tester);
    await check(tester, 'verified-zh-done');
    final ready = find.widgetWithText(FilledButton, AppLocale.zh.translations.verify.productionReady);
    expect(tester.widget<FilledButton>(ready).onPressed, isNotNull);
  }, skip: noFonts);

  testWidgets('with an ear simulator: levels at the eardrum, and the change there', (tester) async {
    await open(tester, save: true);
    // The loudspeaker at 70 dB SPL and some passive isolation, in bands of a sixth of an octave.
    void level(String name, double Function(double f) db) {
      final lines = ['# unit Pa', 'freq_hz,re,im,coherence'];
      for (var i = 0; i < 384; i++) {
        final f = 20 * math.pow(1000, i / 383).toDouble();
        lines.add('$f,${20e-6 * math.pow(10, db(f) / 20)},0,1');
      }
      File(project.path('measurements', '$name.csv')).writeAsStringSync('${lines.join('\n')}\n');
    }

    double openEar(double f) => 70 + 12 * math.exp(-math.pow(math.log(f / 2800), 2) * 2);
    level('O', openEar);
    for (var k = 1; k <= 3; k++) {
      level('P$k', (f) => openEar(f) - (25 + k) / (1 + math.pow(700 / f, 1.3)));
    }
    project.readFiles();
    sound.change(
      input: const EarInput('ea', 'USB Audio CODEC (2- high speed)', 0),
      output: (id: '5b', name: 'USB Audio CODEC (2- high speed)'),
      calibration: Calibration(94, 0.02, DateTime.now()),
    );
    for (final (k, ear) in [(1, true), (2, true), (3, false)]) {
      final curve = [
        for (final f in [50, 100, 200, 500, 1000, 2000, 4000, 10000]) [f, f < 1500 ? -24 + k : 1.5],
      ];
      void write(String kind, String json) => File(project.path('verification', '1-$checkedLevel/$k-$kind.json'))
        ..parent.createSync(recursive: true)
        ..writeAsStringSync(json);
      write('noise', '{"curve": $curve, "mean_db": -24.1, "boost_db": 1.9, "boost_hz": 3100, "outer_db": -30}');
      write('quiet', '{"noise_dba": 1.4, "outer_db": -70}');
      if (ear) write('ear', '{"curve": $curve, "mean_db": -21.8, "boost_db": 1.5, "boost_hz": 2000}');
    }
    for (final locale in AppLocale.values) {
      final t = locale.translations;
      for (final (size, label) in [(_normal, 'normal'), (_smallest, 'smallest')]) {
        final name = '${locale.languageCode}-$label';
        await show(tester, locale, size, workspace(WorkStep.measure));
        await settle(tester);
        await tester.tap(find.text(t.measure.passive));
        await tester.pump();
        expect(find.textContaining('dB SPL'), findsOneWidget);
        expect(find.text(t.measure.isolation), findsOneWidget);
        await check(tester, 'ear-passive-$name');
        await tester.tap(find.text(t.measure.open));
        await tester.pump();
        final start = find.widgetWithText(FilledButton, t.measure.openStart);
        expect(tester.widget<FilledButton>(start).onPressed, isNotNull);
        await check(tester, 'ear-open-$name');
        await show(tester, locale, size, workspace(WorkStep.verify));
        await settle(tester);
        expect(find.text('−21.8 dB'), findsNWidgets(2));
        await tester.tap(find.text(t.verify.atEar));
        await tester.pump();
        expect(find.text(t.verify.atEarHint), findsOneWidget);
        await check(tester, 'ear-verified-$name');
      }
    }
  }, skip: noFonts);

  testWidgets('the sound card', (tester) async {
    final card = sound.card as FakeSound;
    for (final locale in AppLocale.values) {
      final t = locale.translations;
      final setup = SoundSetup(card, null);
      card.tone = 0;
      await show(
        tester,
        locale,
        _smallest,
        ColoredBox(
          color: const Color(0xFF8B94A3),
          child: SoundDialog(setup, key: UniqueKey()),
        ),
      );
      await check(tester, 'sound-none-${locale.languageCode}');
      await tester.tap(find.text(t.measure.none).first);
      await tester.pumpAndSettle();
      await tester.tap(find.text('USB Audio').last);
      await tester.pumpAndSettle();
      await tester.pump(const Duration(milliseconds: 200));
      expect(card.listening, isTrue);
      expect(find.text(t.sound.level(db: '−65')), findsOneWidget); // the room
      await tester.tap(find.text(t.sound.tryOut));
      await tester.pump(const Duration(milliseconds: 200));
      expect(card.playing, isTrue);
      expect(find.text(t.sound.level(db: '−25')), findsOneWidget);
      await tester.tap(find.text(t.run.stop));
      await tester.pump(const Duration(milliseconds: 200));
      expect(card.playing, isFalse);

      // Nothing on the microphone, then the calibrator.
      Future<void> calibrate(Finder result) async {
        await tester.tap(find.text(t.sound.calibrate));
        for (var i = 0; result.evaluate().isEmpty && i < 200; i++) {
          await tester.runAsync(() => Future<void>.delayed(const Duration(milliseconds: 20)));
          await tester.pump(const Duration(milliseconds: 100));
        }
        expect(result, findsOneWidget);
      }

      await calibrate(find.text(t.sound.noTone));
      await check(tester, 'sound-no-tone-${locale.languageCode}');
      card.tone = 0.05;
      await calibrate(find.textContaining('✓'));
      await check(tester, 'sound-calibrated-${locale.languageCode}');

      // Unplugged and back again.
      card.unplugged = true;
      await tester.pump(const Duration(milliseconds: 100));
      for (var i = 0; i < 22; i++) {
        await tester.pump(const Duration(milliseconds: 100));
      }
      expect(find.text(t.deviceError.soundLost), findsOneWidget);
      await check(tester, 'sound-lost-${locale.languageCode}');
      card.unplugged = false;
      for (var i = 0; i < 22; i++) {
        await tester.pump(const Duration(milliseconds: 100));
      }
      expect(find.text(t.deviceError.soundLost), findsNothing);
      await tester.pumpWidget(const SizedBox());
      expect((card.listening, card.playing), (false, false));
    }
  }, skip: noFonts);

  testWidgets('files of other software', (tester) async {
    await open(tester);
    String table(String name, {bool phase = true, double to = 20000}) {
      final out = StringBuffer(phase ? 'freq_hz,re,im\n' : 'Freq(Hz) dB\n');
      for (var i = 0; i < 200; i++) {
        final f = 20 * math.pow(to / 20, i / 199);
        out.writeln(phase ? '$f,${math.cos(f * 3e-4)},${-math.sin(f * 3e-4)}' : '$f -6.0');
      }
      return (File(project.path('elsewhere', name))
            ..parent.createSync()
            ..writeAsStringSync('$out'))
          .path;
    }

    final files = <ImportFile>[];
    await tester.runAsync(() async {
      final noise = [for (var i = 0; i < 96000; i++) math.sin(i * i / 9e4)];
      writeWav(project.path('elsewhere', 'noise_fitting5.wav'), noise, noise);
      for (final f in [
        table('S5.csv'),
        project.path('elsewhere', 'noise_fitting5.wav'),
        table('P1 worn.txt', phase: false),
        table('S6.frd', phase: false),
        table('R6 only up to ten kilohertz.csv', to: 10000),
      ]) {
        files.add(await ImportFile.look(f, project, files));
      }
    });
    for (final locale in AppLocale.values) {
      final t = locale.translations;
      await show(
        tester,
        locale,
        _smallest,
        ColoredBox(
          color: const Color(0xFF8B94A3),
          child: ImportDialog(project, files, key: UniqueKey()),
        ),
      );
      expect(find.textContaining(t.importDialog.noPhase), findsOneWidget);
      expect(find.textContaining(t.importDialog.replaces), findsOneWidget);
      expect(find.text(t.importDialog.start(count: 3)), findsOneWidget);
      await check(tester, 'import-${locale.languageCode}');
    }
  }, skip: noFonts);

  testWidgets('the suggestions', (tester) async {
    await open(tester);
    const before = Outcome(reductionDb: 24.2, boostDb: 3.6, boostHz: 3100, macPerSecond: 3.1e6);
    const after = Outcome(reductionDb: 24.4, boostDb: 2.8, boostHz: 3100, macPerSecond: 3.8e6);
    const more = Outcome(reductionDb: 27, boostDb: 2.9, boostHz: 3100, macPerSecond: 3.1e6);
    const much = Outcome(reductionDb: 36, boostDb: 4.2, boostHz: 2100, macPerSecond: 4.4e6);
    const sections = Change(Setting.feedforwardSections, {}, sections: 6);
    const howl = ProtectionCheck(longestMs: 240, fallsMs: 200, stopped: true, heard: true);
    const heard = ProtectionCheck(longestMs: 0, fallsMs: 0, stopped: false, heard: true);
    final lists = {
      'design': const [
        LeakAdvice(4, 9),
        TrialAdvice(sections, before, after, limitDb: 3, forBoost: true),
        TrialAdvice(Change(Setting.feedbackBand, {}, band: (80, 800)), before, more, limitDb: 3, forBoost: false),
      ],
      'design2': const [
        TrialAdvice(Change(Setting.feedback, {}), before, much, limitDb: 3, forBoost: false),
        TrialAdvice(Change(Setting.feedforwardBand, {}, band: (80, 2000)), before, more, limitDb: 3, forBoost: true),
        TrialAdvice(Change(Setting.feedbackSections, {}, sections: 4), before, more, limitDb: 3, forBoost: false),
      ],
      'verify': [
        HowlAdvice(ProtectionTest.cupped, howl, Change.margin(9), more, before),
        HowlAdvice(ProtectionTest.blocked, heard, Change.margin(9), more, null),
        const WorseAdvice(6.3),
      ],
      'verify2': const [OutlierAdvice(4, 13), BoostAdvice(3.8, 3200, 3), NoiseAdvice(2.6, 2)],
    };
    for (final locale in AppLocale.values) {
      for (final MapEntry(key: name, value: advice) in lists.entries) {
        Advice? done;
        await show(
          tester,
          locale,
          _smallest,
          Scaffold(
            body: Padding(
              padding: const EdgeInsets.fromLTRB(218, 60, 18, 0), // as on a page
              child: Align(
                alignment: Alignment.topCenter,
                child: AdviceStrip(advice, onDo: (a) => done = a),
              ),
            ),
          ),
        );
        await tester.tap(find.text(locale.translations.advice.all(count: 3)));
        await tester.pump();
        await tester.pump(const Duration(milliseconds: 400));
        await check(tester, 'advice-$name-${locale.languageCode}');
        final design = name == 'design', t = locale.translations;
        await tester.tap(find.text(design ? t.measure.repeat(number: 4) : t.advice.close));
        await tester.pump();
        await tester.pump(const Duration(milliseconds: 400));
        expect(done, design ? advice.first : null);
      }
    }
  }, skip: noFonts);

  testWidgets('the dialogs of the last step', (tester) async {
    await open(tester, save: true);
    Future<void> dialog(AppLocale locale, String name, Widget child) async {
      await show(tester, locale, _smallest, ColoredBox(color: const Color(0xFF8B94A3), child: child));
      await check(tester, '$name-${locale.languageCode}');
    }

    for (final locale in AppLocale.values) {
      final t = locale.translations;
      final run = CheckRun(project, device, 1, 5, noise: sound.noise);
      run.states[CheckStage.load] = StageState.done;
      run.states[CheckStage.noise] = StageState.running;
      run
        ..done = 0.5
        ..secondsLeft = 6;
      await dialog(locale, 'check', CheckDialog(run));
      run.states[CheckStage.noise] = StageState.waiting; // nothing to stop
      run.dispose();

      for (final test in ProtectionTest.values) {
        final run = ProtectionRun(project, device, 1, test);
        await dialog(locale, 'protection-${test.name}-begin', ProtectionDialog(run, key: UniqueKey()));
        run.states[test] = StageState.running;
        run
          ..done = 0.2
          ..secondsLeft = 7;
        await dialog(locale, 'protection-${test.name}', ProtectionDialog(run, key: UniqueKey()));
        run.states[test] = StageState.done;
        final bad = test == ProtectionTest.impact;
        run.result = switch (test) {
          ProtectionTest.cupped => const ProtectionCheck(longestMs: 40, fallsMs: 28, stopped: true),
          ProtectionTest.impact => const ProtectionCheck(longestMs: 1240, fallsMs: 1200, stopped: false),
          _ => const ProtectionCheck(longestMs: 0, fallsMs: 0, stopped: false),
        };
        await dialog(locale, 'protection-${test.name}-result', ProtectionDialog(run, key: UniqueKey()));
        final next = bad ? t.protection.failed : t.protection.next;
        FilledButton button() => tester.widget(find.widgetWithText(FilledButton, next));
        expect(button().onPressed, isNull);
        await tester.tap(find.text(t.protection.no));
        await tester.pump();
        expect(button().onPressed, isNotNull);
        await tester.tap(find.text(t.protection.yes));
        await tester.pump();
        expect(find.text(t.protection.failed), findsOneWidget);
        run.dispose();
      }
    }
  }, skip: noFonts);

  testWidgets('the dialogs', (tester) async {
    await open(tester);
    Future<void> dialog(AppLocale locale, String name, Widget child, {Size size = _smallest}) async {
      await show(tester, locale, size, ColoredBox(color: const Color(0xFF8B94A3), child: child));
      await check(tester, '$name-${locale.languageCode}');
    }

    for (final locale in AppLocale.values) {
      final t = locale.translations;
      device.put(DeviceState.searching);
      await dialog(locale, 'connect-searching', ConnectDialog(project, device));
      device.put(DeviceState.binding, model: 'NM-Buds');
      await tester.pump();
      await check(tester, 'connect-binding-${locale.languageCode}');
      device.put(DeviceState.off, problem: const DeviceException('not_found', ''));
      await tester.pump();
      await check(tester, 'connect-failed-${locale.languageCode}');
      expect(find.text(t.deviceError.notFound), findsOneWidget);

      final ear = EarMicrophone(sound.card, const EarInput('ea', 'USB Audio', 0), null);
      final beside = FittingRun(project, device, 5, noise: sound.noise, ear: ear);
      beside.states[Path.secondary] = StageState.done;
      beside.states[Path.primary] = beside.states[Path.passive] = StageState.running;
      beside
        ..done = 0.4
        ..secondsLeft = 9;
      await dialog(locale, 'measure-dialog-ear', MeasureDialog(beside));
      expect(find.text(t.run.passiveBeside), findsOneWidget);
      final openEar = OpenEarRun(project, ear, sound.noise);
      await dialog(locale, 'open-ear-begin', OpenEarDialog(openEar));

      final run = FittingRun(project, device, 5, noise: sound.noise);
      await dialog(locale, 'measure-dialog-begin', MeasureDialog(run));
      run.states[Path.secondary] = StageState.done;
      run.states[Path.primary] = StageState.running;
      run
        ..done = 0.4
        ..secondsLeft = 9;
      await dialog(locale, 'measure-dialog-running', MeasureDialog(run));
      expect(find.textContaining(t.run.left(seconds: 9)), findsOneWidget);
      run.states[Path.primary] = StageState.failed;
      run.failure = 'noise_weak';
      await dialog(locale, 'measure-dialog-failed', MeasureDialog(run));
      expect(find.text(t.deviceError.noiseWeak), findsOneWidget);
      run.states[Path.primary] = StageState.waiting; // nothing to stop
      run.dispose();

      await dialog(
        locale,
        'band',
        BandDialog(title: t.bandDialog.feedforward, band: const (80, 2000), outside: 6, most: 20000),
      );
      await tester.enterText(find.byType(TextField).first, '3000'); // above the end of the band
      await tester.pump();
      FilledButton ok() => tester.widget(find.widgetWithText(FilledButton, t.bandDialog.ok));
      expect(ok().onPressed, isNull);
      await tester.enterText(find.byType(TextField).first, '100');
      await tester.pump();
      expect(ok().onPressed, isNotNull);

      await dialog(locale, 'levels', LevelDialog(project.settings.levels, feedback: true));
      await tester.tap(find.text(t.levelDialog.add));
      await tester.pump();
      expect(find.text(t.levelDialog.delete), findsNWidgets(4));
      await check(tester, 'levels-added-${locale.languageCode}');
    }
  }, skip: noFonts);

  testWidgets('the form saves what is entered, and nothing that is wrong', (tester) async {
    await open(tester);
    await show(tester, AppLocale.zh, _normal, workspace(WorkStep.model));
    await settle(tester);
    Future<void> enter(int field, String text) async {
      await tester.enterText(find.byType(TextField).at(field), text);
      await tester.testTextInput.receiveAction(TextInputAction.done);
      await tester.pump();
    }

    await enter(0, 'NM|Buds #2 左');
    await until(tester, () => project.settings.name == 'NMBuds 2 左');
    await enter(3, '20');
    await until(tester, () => project.settings.passReductionDb == 20);
    await enter(3, '99');
    expect(find.text(AppLocale.zh.translations.model.range(from: '0', to: '60')), findsOneWidget);
    await check(tester, 'model-zh-wrong');
    await tester.tap(find.text(AppLocale.zh.translations.app.left));
    await until(tester, () => project.settings.side == 'left');
    expect(project.settings.passReductionDb, 20);
    await settle(tester);
  }, skip: noFonts);
}
