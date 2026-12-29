// SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
// SPDX-License-Identifier: Apache-2.0
import 'dart:io';

import 'package:flutter/services.dart';
import 'package:path/path.dart' as p;

/// The project to practise with (assets/example/): a synthetic earphone, measured and with one design.
class Example {
  static const _from = 'assets/example/';

  /// Copies it into [folder] unless it is there already: what was tried with it stays.
  static Future<void> copy(String folder, {AssetBundle? assets}) async {
    if (File(p.join(folder, 'project.ini')).existsSync()) return;
    final bundle = assets ?? rootBundle, manifest = await AssetManifest.loadFromAssetBundle(bundle);
    const last = '${_from}project.ini'; // with it the copy counts as complete
    final names = manifest.listAssets().where((a) => a.startsWith(_from) && a != last);
    for (final name in [...names, last]) {
      final data = await bundle.load(name);
      final file = File(p.joinAll([folder, ...name.substring(_from.length).split('/')]));
      await file.parent.create(recursive: true);
      await file.writeAsBytes(data.buffer.asUint8List(data.offsetInBytes, data.lengthInBytes), flush: true);
    }
  }
}
