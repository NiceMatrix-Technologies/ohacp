// SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
// SPDX-License-Identifier: Apache-2.0
//
// Compiles the Designer core (../core) with what it uses of dsp/ and proto/, and the sound card module (../sound)
// with miniaudio, into the app.
import 'dart:io';

import 'package:code_assets/code_assets.dart';
import 'package:hooks/hooks.dart';
import 'package:native_toolchain_c/native_toolchain_c.dart';

/// Of dsp/ and proto/ only the engine with its logarithm, the parameter block and its signature.
const _used = [
  'dsp/src/ohacp_anc.c',
  'dsp/src/ohacp_anc_block.c',
  'dsp/src/ohacp_anc_check.c',
  'dsp/src/ohacp_dsp_fft.c',
  'dsp/src/ohacp_nr_tables.c',
  'proto/src/ohacp_aes.c',
  'proto/src/ohacp_cmac.c',
];

void main(List<String> args) async {
  await build(args, (input, output) async {
    if (!input.config.buildCodeAssets) return;
    final root = input.packageRoot.resolve('../../../');
    final core = Directory.fromUri(root.resolve('tools/openanc-designer/core/src/'));
    final sound = Directory.fromUri(root.resolve('tools/openanc-designer/sound/'));
    final sources = [
      for (final folder in [core, sound])
        for (final f in folder.listSync().whereType<File>())
          if (f.path.endsWith('.c') && !f.path.endsWith('test_sound.c')) f.path,
      for (final f in _used) root.resolve(f).toFilePath(),
    ]..sort();
    final windows = input.config.code.targetOS == OS.windows;
    await CBuilder.library(
      name: 'oad_core',
      assetName: 'src/core/oad.dart',
      sources: sources,
      includes: [
        for (final d in [
          'tools/openanc-designer/core/include',
          'tools/openanc-designer/core/src',
          'tools/openanc-designer/sound',
          'third_party/miniaudio',
          'dsp/include',
          'proto/include',
        ])
          root.resolve(d).toFilePath(),
      ],
      std: windows ? 'c11' : 'c99',
      flags: [if (windows) '/utf-8'],
      defines: {if (windows) '_CRT_SECURE_NO_WARNINGS': null},
      optimizationLevel: OptimizationLevel.o2,
    ).run(input: input, output: output);
    output.dependencies.addAll([core.uri, sound.uri, for (final s in sources) Uri.file(s)]);
  });
}
