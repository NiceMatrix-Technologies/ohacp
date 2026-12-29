// SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
// SPDX-License-Identifier: Apache-2.0
import 'package:flutter_test/flutter_test.dart';
import 'package:openanc_designer/src/project/project_ini.dart';

void main() {
  test('changes one value and leaves the rest alone', () {
    final ini = ProjectIni('# mine\nname = A#1   # model\nff_sections = 6\nlevel = a 1 1\nlevel = b 1 0\n')
      ..set('name', 'B')
      ..set('ff_sections', '4')
      ..set('ff_band_hz', '80 2000');
    expect(
      ini.text,
      '# mine\nname = B   # model\nff_sections = 4\nlevel = a 1 1\nlevel = b 1 0\nff_band_hz = 80 2000\n',
    );
  });

  test('a key in a comment is not the key', () {
    expect((ProjectIni('# rate_hz = 1\n')..set('rate_hz', '2')).text, '# rate_hz = 1\nrate_hz = 2\n');
  });

  test('Windows line ends stay', () {
    expect((ProjectIni('a = 1\r\nb = 2\r\n')..set('a', '3')).text, 'a = 3\r\nb = 2\r\n');
  });

  test('replaces all levels where the first one was', () {
    final ini = ProjectIni('a = 1\nlevel = x 1 1\nb = 2\nlevel = y 1 1\n')
      ..setAll('level', ['p 1 0', 'q 0 1', 'r 1 1']);
    expect(ini.text, 'a = 1\nlevel = p 1 0\nlevel = q 0 1\nlevel = r 1 1\nb = 2\n');
    expect((ProjectIni('a = 1\n')..setAll('level', ['p 1 0'])).text, 'a = 1\nlevel = p 1 0\n');
  });
}
