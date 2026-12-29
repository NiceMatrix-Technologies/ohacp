// SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
// SPDX-License-Identifier: Apache-2.0
import 'dart:io';

import 'package:flutter_test/flutter_test.dart';
import 'package:openanc_designer/src/advice/advice.dart';
import 'package:openanc_designer/src/advice/advisor.dart';
import 'package:openanc_designer/src/device/device.dart';
import 'package:openanc_designer/src/learn/example.dart';
import 'package:openanc_designer/src/learn/guide.dart';
import 'package:openanc_designer/src/project/project.dart';
import 'package:openanc_designer/src/project/verification.dart';

/// What the start page offers to somebody who is new: the guide and the example project.
void main() {
  TestWidgetsFlutterBinding.ensureInitialized();

  test('the guide becomes a page, in both languages', () async {
    for (final language in ['zh', 'en']) {
      final file = File(await Guide.write(language)), page = file.readAsStringSync();
      expect(page, contains('<table>'));
      expect(page, contains('lang="$language"'));
      expect(RegExp('href="(?!https?:)').hasMatch(page), isFalse);
      expect(page, contains('OHACP_CFG_ANC_DEBUG'));
      file.deleteSync();
    }
  });

  test('the example project practises with its own simulated earphone', () async {
    final folder = Directory.systemTemp.createTempSync('oad-example');
    addTearDown(() => folder.deleteSync(recursive: true));
    final example = Directory('${folder.path}/engineer\'s 示例')..createSync();
    await Example.copy(example.path);
    final device = Device.simulated(example.path);
    await device.connect(example.path);
    expect(device.simulated, isTrue);
    final result = await device.run('noise', values: {'fitting': 6, 'seconds': 5});
    expect(File(result['wav'] as String).existsSync(), isTrue);
    await device.disconnect();
    expect(File('${example.path}/simulated-earphone.bin').existsSync(), isTrue);
  }, skip: Platform.environment['OAD_PROGRAMS'] == null ? 'OAD_PROGRAMS is not set: run tool/test.sh' : null);

  test('the example opens, has something left to do, and keeps what was changed', () async {
    final folder = Directory.systemTemp.createTempSync('oad-example');
    addTearDown(() => folder.deleteSync(recursive: true));
    await Example.copy(folder.path);
    final project = Project(folder.path);
    await project.open();
    expect((project.canDesign, project.nextFitting), (true, 6));
    expect(project.designs, [1]);
    expect(project.canDesignTransparency, isTrue);
    expect(project.leak?.fitting, 4);
    expect(project.settings.hasKey, isTrue);
    final checks = project.checks(1, checkedLevel);
    expect([for (final c in checks) c.passes(project.settings)], [true, true, true, false]);
    expect(project.protection(1, checkedLevel).keys, [ProtectionTest.cupped, ProtectionTest.pulled]);
    expect(project.missing(1), 4);

    await project.change({'ff_sections': '4'}, redesign: false);
    await Example.copy(folder.path);
    await project.open();
    expect(project.settings.ffSections, 4);

    // The fitting that leaks stands out in both steps.
    await project.design();
    final advisor = Advisor(project, trials: false);
    expect((advisor.design.single as LeakAdvice).fitting, 4);
    expect((advisor.verify.single as OutlierAdvice).fitting, 4);
    advisor.dispose();
  }, timeout: const Timeout(Duration(minutes: 3)));
}
