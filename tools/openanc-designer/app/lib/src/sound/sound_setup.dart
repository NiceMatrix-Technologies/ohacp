// SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
// SPDX-License-Identifier: Apache-2.0
import 'dart:convert';
import 'dart:io';
import 'dart:math' as math;

import 'package:flutter/foundation.dart';
import 'package:path/path.dart' as p;

import '../project/recents.dart';
import 'ear_microphone.dart';
import 'noise_player.dart';
import 'sound_card.dart';

/// The microphone of the ear simulator.
class EarInput {
  const EarInput(this.id, this.name, this.channel);

  final String id, name;

  /// From 0.
  final int channel;
}

/// What a sound calibrator of [db] dB SPL gave: the RMS relative to full scale.
class Calibration {
  const Calibration(this.db, this.rms, this.at);

  final double db, rms;
  final DateTime at;

  /// The sound pressure of a full scale sample.
  double get fullScalePa => 20e-6 * math.pow(10, db / 20) / rms;
}

/// Which sound devices to use and how the microphone is calibrated. That belongs to the desk, not to a project,
/// so it is kept beside the list of projects.
class SoundSetup extends ChangeNotifier {
  SoundSetup(this.card, this.file) {
    _read();
  }

  factory SoundSetup.ofUser() {
    final recents = Recents.ofUser();
    return SoundSetup(
      SoundCard.ofSystem(),
      recents == null ? null : File(p.join(recents.file.parent.path, 'sound.json')),
    );
  }

  final SoundCard card;

  /// Null: not remembered.
  final File? file;

  EarInput? input;

  /// Null: the loudspeaker the system uses.
  ({String id, String name})? output;
  Calibration? calibration;

  /// Null when there is no ear simulator.
  EarMicrophone? get ear => input == null ? null : EarMicrophone(card, input!, calibration);

  NoisePlayer get noise => noiseOn(output?.id ?? '');

  /// On a loudspeaker that is only tried out.
  NoisePlayer noiseOn(String id) => NoisePlayer(card, id);

  void change({required EarInput? input, required ({String id, String name})? output, Calibration? calibration}) {
    this.input = input;
    this.output = output;
    this.calibration = calibration;
    _write();
    notifyListeners();
  }

  void _read() {
    if (file == null || !file!.existsSync()) return;
    try {
      final j = jsonDecode(file!.readAsStringSync()) as Map<String, dynamic>;
      final i = j['input'] as Map?, o = j['output'] as Map?, c = j['calibration'] as Map?;
      input = i == null ? null : EarInput(i['id'] as String, i['name'] as String, i['channel'] as int);
      output = o == null ? null : (id: o['id'] as String, name: o['name'] as String);
      calibration = c == null
          ? null
          : Calibration(
              (c['db'] as num).toDouble(),
              (c['rms'] as num).toDouble(),
              DateTime.parse(c['at'] as String),
            );
    } on Object {
      input = output = calibration = null; // damaged: to be set again
    }
  }

  void _write() {
    final i = input, o = output, c = calibration;
    try {
      file
        ?..parent.createSync(recursive: true)
        ..writeAsStringSync(
          jsonEncode({
            'input': ?(i == null ? null : {'id': i.id, 'name': i.name, 'channel': i.channel}),
            'output': ?(o == null ? null : {'id': o.id, 'name': o.name}),
            'calibration': ?(c == null ? null : {'db': c.db, 'rms': c.rms, 'at': c.at.toIso8601String()}),
          }),
        );
    } on FileSystemException {
      // Only for this time, then.
    }
  }
}
