// SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
// SPDX-License-Identifier: Apache-2.0
import 'dart:io';
import 'dart:math' as math;
import 'dart:typed_data';

import 'package:openanc_designer/src/device/device.dart';
import 'package:openanc_designer/src/sound/sound_card.dart';
import 'package:path/path.dart' as p;

/// A project with the paths of a synthetic earphone, the one of core/tests/plant.c: three fittings, pure delays
/// times short filters. The shapes are made up.
Directory makeProject() {
  final folder = Directory.systemTemp.createTempSync('oad 耳机');
  File(p.join(folder.path, 'project.ini')).writeAsStringSync(
    '# synthetic earphone\nname = Test Earphone\nside = right\nrate_hz = 48000\n'
    'ff_sections = 6\nff_band_hz = 100 1500\nfb_sections = 4\nfb_band_hz = 80 800\nmusic_sections = 4\n'
    'transparency_sections = 5\ntransparency_band_hz = 100 6000\nout_limit_dbfs = -1\n'
    'level = strong 1.0 1.0\nlevel = medium 0.6 0.6\nlevel = wind 0.3 1.0\n',
  );
  const leak = [60.0, 80.0, 130.0], gain = [0.8, 0.75, 0.7];
  for (var k = 0; k < 3; k++) {
    final inner = _Path(7, 0.5, [_lowPass(1500, 0.6), _peak(400, 1, 3)]);
    final outer = _Path(1, 1, [_lowPass(12000, 0.7071)]);
    final speaker = _Path(2, gain[k], [_highPass(leak[k], 0.7071), _peak(3000, 2, 6), _lowPass(9000, 0.7071)]);
    _save(folder, 'R${k + 1}', (w) => inner.at(w) / outer.at(w));
    _save(folder, 'S${k + 1}', speaker.at);
    _save(folder, 'P${k + 1}', inner.at);
  }
  _save(folder, 'O', _Path(0, 1, [_peak(2800, 1.5, 12)]).at);
  return folder;
}

void _save(Directory folder, String name, _C Function(double w) h) {
  final lines = ['freq_hz,re,im'];
  for (var i = 0; i < 400; i++) {
    final f = 15 * math.pow(22000 / 15, i / 399).toDouble(), v = h(2 * math.pi * f / 48000);
    lines.add('$f,${v.re},${v.im}');
  }
  File(p.join(folder.path, 'measurements', '$name.csv'))
    ..parent.createSync(recursive: true)
    ..writeAsStringSync('${lines.join('\n')}\n');
}

class _C {
  const _C(this.re, this.im);

  final double re, im;

  _C operator *(_C o) => _C(re * o.re - im * o.im, re * o.im + im * o.re);
  _C operator /(_C o) {
    final d = o.re * o.re + o.im * o.im;
    return _C((re * o.re + im * o.im) / d, (im * o.re - re * o.im) / d);
  }
}

class _Path {
  _Path(this.delay, this.gain, this.filters);

  final int delay;
  final double gain;

  /// b0, b1, b2, a0, a1, a2 (RBJ cookbook).
  final List<List<double>> filters;

  _C at(double w) {
    final z1 = _C(math.cos(w), -math.sin(w)), z2 = z1 * z1;
    _C sum(double a, double b, double c) => _C(a + b * z1.re + c * z2.re, b * z1.im + c * z2.im);
    var h = _C(gain * math.cos(w * delay), -gain * math.sin(w * delay));
    for (final f in filters) {
      h = h * (sum(f[0], f[1], f[2]) / sum(f[3], f[4], f[5]));
    }
    return h;
  }
}

(double, double) _angle(double f, double q) {
  final w = 2 * math.pi * f / 48000;
  return (math.sin(w) / (2 * q), math.cos(w));
}

List<double> _lowPass(double f, double q) {
  final (al, c) = _angle(f, q);
  return [(1 - c) / 2, 1 - c, (1 - c) / 2, 1 + al, -2 * c, 1 - al];
}

List<double> _highPass(double f, double q) {
  final (al, c) = _angle(f, q);
  return [(1 + c) / 2, -(1 + c), (1 + c) / 2, 1 + al, -2 * c, 1 - al];
}

List<double> _peak(double f, double q, double db) {
  final (al, c) = _angle(f, q);
  final a = math.pow(10, db / 40).toDouble();
  return [1 + al * a, -2 * c, 1 - al * a, 1 + al / a, -2 * c, 1 - al / a];
}

/// Python 3 as it is called here; the helper needs it anyway.
final python = Platform.isWindows ? 'python' : 'python3';

/// A room with a loudspeaker and an ear simulator: white noise, quiet or loud. What it records is as long as
/// [seconds], whatever the time that passed.
class FakeSound extends SoundCard {
  static const ear = SoundDevice('ea', 'USB Audio', 4), other = SoundDevice('0b', 'Built-in Microphone', 1);
  static const speaker = SoundDevice('5b', 'USB Audio', 2, standard: true);

  /// Amplitudes; the noise is what gets into the ear.
  double noise = 0.1, room = 0.001;
  bool allowed = true, unplugged = false, playing = false, listening = false;

  /// A tone in the ear instead of everything else.
  double tone = 0;
  static const seconds = 5;

  @override
  SoundDevices devices() =>
      unplugged ? (inputs: const [other], outputs: const []) : (inputs: const [ear, other], outputs: const [speaker]);

  @override
  Future<bool> mayListen() async => allowed;

  void _there() {
    if (unplugged) throw const DeviceException('sound_lost', '');
  }

  @override
  void listen(String id, int channel) {
    _there();
    listening = true;
  }

  double get _now => playing ? noise : room;

  @override
  ({double power, double peak}) meter() {
    _there();
    if (!listening) throw const DeviceException('sound_lost', 'closed');
    return (power: _now * _now / 3, peak: _now);
  }

  @override
  void keep() => _there();

  @override
  void save(String wav, {int trimMs = 0}) {
    _there();
    final random = math.Random(7), a = _now;
    writeWav(wav, [
      for (var i = 0; i < 48000 * seconds; i++)
        tone > 0
            ? tone * math.sin(2 * math.pi * 1000 * i / 48000)
            : (a * (2 * random.nextDouble() - 1)).clamp(-1.0, 1.0),
    ]);
  }

  @override
  void deafen() => listening = false;

  @override
  void play(String id, Int16List samples) {
    _there();
    playing = true;
  }

  @override
  void checkPlaying() => _there();

  @override
  void silence() => playing = false;
}

/// 48 kHz, 32 bit float; [right] makes it two channels.
void writeWav(String path, List<double> left, [List<double>? right]) {
  final channels = right == null ? 1 : 2, n = left.length * channels, out = ByteData(44 + 4 * n);
  void text(int at, String s) {
    for (var i = 0; i < s.length; i++) {
      out.setUint8(at + i, s.codeUnitAt(i));
    }
  }

  text(0, 'RIFF');
  text(8, 'WAVEfmt ');
  text(36, 'data');
  out
    ..setUint32(4, 36 + 4 * n, Endian.little)
    ..setUint32(16, 16, Endian.little)
    ..setUint16(20, 3, Endian.little)
    ..setUint16(22, channels, Endian.little)
    ..setUint32(24, 48000, Endian.little)
    ..setUint32(28, 48000 * 4 * channels, Endian.little)
    ..setUint16(32, 4 * channels, Endian.little)
    ..setUint16(34, 32, Endian.little)
    ..setUint32(40, 4 * n, Endian.little);
  for (var i = 0; i < left.length; i++) {
    out.setFloat32(44 + 4 * channels * i, left[i], Endian.little);
    if (right != null) out.setFloat32(48 + 8 * i, right[i], Endian.little);
  }
  File(path)
    ..parent.createSync(recursive: true)
    ..writeAsBytesSync(out.buffer.asUint8List());
}
