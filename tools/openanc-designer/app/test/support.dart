// SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
// SPDX-License-Identifier: Apache-2.0
import 'dart:io';
import 'dart:math' as math;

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
