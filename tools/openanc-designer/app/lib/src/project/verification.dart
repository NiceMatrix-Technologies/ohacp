// SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
// SPDX-License-Identifier: Apache-2.0
import 'dart:convert';
import 'dart:io';

import 'package:path/path.dart' as p;

import 'settings.dart';

/// The level that is measured in the earphone. It stands for the design: the others use the same filters with
/// less gain, and their margins are checked when it is made.
const checkedLevel = 'level1';

/// What was measured with a design in the earphone (verification/, written by device/oad_serve.py).
class FittingCheck {
  FittingCheck(this.fitting, this.curve, this.meanDb, this.boostDb, this.boostHz, this.noiseDba, [this.ear]);

  final int fitting;

  /// (Hz, dB): change at the inner microphone.
  final List<(double, double)> curve;
  final double meanDb, boostDb, boostHz;

  /// Null until it was measured in silence.
  final double? noiseDba;

  /// The change at the ear simulator, for information: not every desk has one.
  final ({List<(double, double)> curve, double meanDb})? ear;

  static List<(double, double)> _curve(Map<String, dynamic> j) => [
    for (final v in j['curve'] as List) (_number((v as List)[0]), _number(v[1])),
  ];

  /// Null while the noise is not measured.
  bool? passes(ProjectSettings s) {
    if (-meanDb < s.passReductionDb || boostDb > s.passBoostDb) return false;
    return noiseDba == null ? null : noiseDba! <= s.passNoiseDba;
  }

  /// The checks of a design, e.g. of level1, in order of the fittings.
  static List<FittingCheck> load(String project, int design, String what) {
    final folder = p.join(project, 'verification', '$design-$what');
    final out = <FittingCheck>[];
    for (var k = 1; k <= 8; k++) {
      final noise = _read(p.join(folder, '$k-noise.json')), quiet = _read(p.join(folder, '$k-quiet.json'));
      final ear = _read(p.join(folder, '$k-ear.json'));
      if (noise == null) continue;
      out.add(
        FittingCheck(
          k,
          _curve(noise),
          _number(noise['mean_db']),
          _number(noise['boost_db']),
          _number(noise['boost_hz']),
          quiet == null ? null : _number(quiet['noise_dba']),
          ear == null ? null : (curve: _curve(ear), meanDb: _number(ear['mean_db'])),
        ),
      );
    }
    return out;
  }
}

/// What the engineer does to the earphone while the noise cancellation runs; the names are those of the files.
enum ProtectionTest { cupped, pulled, impact, blocked }

/// The recording of a protection test, and what the engineer heard.
class ProtectionCheck {
  const ProtectionCheck({required this.longestMs, required this.fallsMs, required this.stopped, this.heard});

  /// Provisional, until real earphones have been measured.
  static const longestAllowedMs = 100;

  /// The longest howl, and how long it took until it got quieter; 0: none.
  final double longestMs, fallsMs;

  /// The protection of the earphone switched the noise cancellation off.
  final bool stopped;

  /// The engineer heard howling or distortion; null: not asked yet.
  final bool? heard;

  bool get howls => longestMs > longestAllowedMs;
  bool get passes => !howls && heard == false;

  ProtectionCheck answered({required bool heard}) =>
      ProtectionCheck(longestMs: longestMs, fallsMs: fallsMs, stopped: stopped, heard: heard);

  static String _file(String project, int design, String what, ProtectionTest test) =>
      p.join(project, 'verification', '$design-$what', 'protection-${test.name}.json');

  void save(String project, int design, String what, ProtectionTest test) {
    final values = {'longest_ms': longestMs, 'falls_ms': fallsMs, 'stopped': stopped, 'heard': heard};
    File(_file(project, design, what, test)).writeAsStringSync('${jsonEncode(values)}\n', flush: true);
  }

  static Map<ProtectionTest, ProtectionCheck> load(String project, int design, String what) => {
    for (final test in ProtectionTest.values)
      if (_read(_file(project, design, what, test)) case final j?)
        test: ProtectionCheck(
          longestMs: _number(j['longest_ms']),
          fallsMs: _number(j['falls_ms']),
          stopped: j['stopped'] as bool,
          heard: j['heard'] as bool?,
        ),
  };
}

double _number(Object? v) => (v as num).toDouble();

Map<String, dynamic>? _read(String path) {
  final file = File(path);
  if (!file.existsSync()) return null;
  try {
    return jsonDecode(file.readAsStringSync()) as Map<String, dynamic>;
  } on FormatException {
    return null;
  }
}
