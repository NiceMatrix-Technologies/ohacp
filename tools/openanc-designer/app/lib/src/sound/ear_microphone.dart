// SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
// SPDX-License-Identifier: Apache-2.0
import 'dart:io';
import 'dart:math' as math;

import '../core/oad.dart';
import '../device/device.dart';
import 'sound_card.dart';
import 'sound_setup.dart';

/// The microphone of the ear simulator while something is measured: at the place of the eardrum. Failures are
/// [DeviceException]s with `ear_...` or `sound_lost`.
class EarMicrophone {
  const EarMicrophone(this.card, this.input, this.calibration);

  final SoundCard card;
  final EarInput input;
  final Calibration? calibration;

  /// How much louder than the silence the noise has to be in every octave, dB. With less the level would be wrong by
  /// more than 1 dB.
  static const least = 6.0;

  /// Left out at both ends of a recording that goes along with one of the earphone.
  static const trimMs = 400;

  Future<void> open() async {
    if (!await card.mayListen()) throw const DeviceException('ear_denied', '');
    card.listen(input.id, input.channel);
  }

  void close() => card.deafen();

  void keep() => card.keep();

  void save(String wav) {
    File(wav).parent.createSync(recursive: true);
    card.save(wav, trimMs: trimMs);
  }

  /// Records for so many seconds; ends at once with `cancelled` when [cancelled] says so.
  Future<void> record(
    String wav,
    int seconds, {
    void Function(double done)? progress,
    required bool Function() cancelled,
  }) async {
    final clock = Stopwatch()..start(), ms = 1000 * seconds + 2 * trimMs;
    keep();
    while (clock.elapsedMilliseconds < ms) {
      await Future<void>.delayed(const Duration(milliseconds: 100));
      if (cancelled()) throw const DeviceException('cancelled', '');
      card.meter(); // throws when it was unplugged
      progress?.call(math.min(1, clock.elapsedMilliseconds / ms));
    }
    save(wav);
  }

  /// Makes a measurement file of levels from a recording of the noise and one of the silence.
  Future<void> level(String wav, String quiet, String csv) async {
    final pa = calibration?.fullScalePa, draft = '$csv.part', file = File(draft);
    if (file.existsSync()) file.deleteSync();
    file.parent.createSync(recursive: true);
    final r = await Oad.earLevel(wav, draft, quiet: quiet, fullScalePa: pa);
    try {
      final margin = (r['margin_db'] as num).toDouble();
      _check(r, offsetDb: pa == null ? 0 : 20 * math.log(pa / 20e-6) / math.ln10);
      if (margin < least) throw DeviceException('ear_weak', '${margin.toStringAsFixed(1)} dB');
      file.renameSync(csv);
    } finally {
      if (file.existsSync()) file.deleteSync();
    }
  }

  /// What changes between two recordings: the JSON of oad_app_ear_change().
  Future<Map<String, dynamic>> change(String off, String on) async {
    final r = await Oad.earChange(off, on);
    _check(r);
    return r;
  }

  void _check(Map<String, dynamic> r, {double offsetDb = 0}) {
    final level = (r['level_db'] as num).toDouble() - offsetDb, peak = (r['peak'] as num).toDouble();
    if (level < -90) throw DeviceException('ear_silent', '${level.toStringAsFixed(0)} dBFS');
    if (peak >= 0.999) throw DeviceException('ear_overload', 'peak ${peak.toStringAsFixed(3)}');
  }
}

/// Records along with the earphone, which tells when it records and when it has begun to copy: one file each time.
class EarCompanion {
  EarCompanion(this.ear, this.files);

  final EarMicrophone ear;
  final List<String> files;

  /// Why nothing can be recorded; the earphone goes on without.
  DeviceException? problem;
  int _saved = 0;
  bool _keeping = false;

  bool get complete => problem == null && _saved == files.length;

  /// For the progress of the earphone (Device.run).
  void follow(bool fetching) {
    if (problem != null || _saved == files.length || fetching != _keeping) return;
    try {
      if (fetching) {
        ear.save(files[_saved++]);
      } else {
        ear.keep();
      }
      _keeping = !fetching;
    } on DeviceException catch (e) {
      problem = e;
    }
  }
}
