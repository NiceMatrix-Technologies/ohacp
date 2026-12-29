// SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
// SPDX-License-Identifier: Apache-2.0
import 'dart:ffi';
import 'dart:io';
import 'dart:math' as math;
import 'dart:typed_data';

import 'package:ffi/ffi.dart';
import 'package:path/path.dart' as p;

/// Plays pink noise on the computer's own sound output, the loudspeaker of a measurement. The volume is the
/// one set on the computer.
class NoisePlayer {
  Process? _process;
  Directory? _folder;
  bool _stopped = false;

  static const seconds = 60;

  Future<void> start() async {
    _stopped = false;
    final folder = _folder = Directory.systemTemp.createTempSync('oad-noise');
    final file = File(p.join(folder.path, 'noise.wav'))..writeAsBytesSync(pinkNoise());
    if (Platform.isWindows) {
      final name = file.path.toNativeUtf16();
      _playSound(name, nullptr, _async | _loop | _filename | _noDefault);
      malloc.free(name);
    } else {
      _repeat(file.path).ignore();
    }
  }

  /// Plays while [measure] runs; it begins when the noise has settled.
  Future<T> during<T>(Future<T> Function() measure) async {
    await start();
    try {
      await Future<void>.delayed(const Duration(milliseconds: 1500));
      return await measure();
    } finally {
      stop();
    }
  }

  Future<void> _repeat(String file) async {
    while (!_stopped) {
      final process = _process = await Process.start('/usr/bin/afplay', [file]);
      if (_stopped) process.kill();
      await process.exitCode;
    }
  }

  void stop() {
    _stopped = true;
    if (Platform.isWindows) _playSound(nullptr, nullptr, 0);
    _process?.kill();
    _process = null;
    try {
      _folder?.deleteSync(recursive: true);
    } on FileSystemException {
      // The system clears its temporary folder.
    }
    _folder = null;
  }

  /// A mono WAV file, 48 kHz, 16 bit: the sum of random numbers that change half as often each
  /// (Voss-McCartney). It fades in over half a second.
  static Uint8List pinkNoise([int seconds = seconds, int seed = 1]) {
    const rate = 48000, rows = 12;
    final n = rate * seconds, out = ByteData(44 + 2 * n), random = math.Random(seed);
    void text(int at, String s) {
      for (var i = 0; i < s.length; i++) {
        out.setUint8(at + i, s.codeUnitAt(i));
      }
    }

    text(0, 'RIFF');
    out.setUint32(4, 36 + 2 * n, Endian.little);
    text(8, 'WAVEfmt ');
    out
      ..setUint32(16, 16, Endian.little)
      ..setUint16(20, 1, Endian.little)
      ..setUint16(22, 1, Endian.little)
      ..setUint32(24, rate, Endian.little)
      ..setUint32(28, 2 * rate, Endian.little)
      ..setUint16(32, 2, Endian.little)
      ..setUint16(34, 16, Endian.little);
    text(36, 'data');
    out.setUint32(40, 2 * n, Endian.little);
    final row = List<double>.generate(rows, (_) => random.nextDouble() - 0.5);
    var sum = row.reduce((a, b) => a + b);
    for (var i = 0; i < n; i++) {
      final k = i == 0 ? 0 : (i & -i).bitLength - 1; // how often i can be halved
      if (k < rows) {
        final v = random.nextDouble() - 0.5;
        sum += v - row[k];
        row[k] = v;
      }
      final v = (sum + random.nextDouble() - 0.5) * 32767 * 0.14 * math.min(1, i / (rate / 2));
      out.setInt16(44 + 2 * i, v.round().clamp(-32767, 32767), Endian.little);
    }
    return out.buffer.asUint8List();
  }

  static const _async = 0x1, _noDefault = 0x2, _loop = 0x8, _filename = 0x20000;
  static final _playSound = DynamicLibrary.open('winmm.dll')
      .lookupFunction<
        Int32 Function(Pointer<Utf16>, Pointer<Void>, Uint32),
        int Function(Pointer<Utf16>, Pointer<Void>, int)
      >('PlaySoundW');
}
