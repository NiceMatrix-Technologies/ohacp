// SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
// SPDX-License-Identifier: Apache-2.0
import 'dart:io';

import 'package:path/path.dart' as p;

/// The programs delivered with the app (../../../../package/programs.sh).
class Programs {
  const Programs(this.folder);

  /// Those inside the app; OAD_PROGRAMS names another folder during development.
  factory Programs.ofApp() {
    final app = p.dirname(Platform.resolvedExecutable);
    return Programs(
      Platform.environment['OAD_PROGRAMS'] ??
          (Platform.isMacOS ? p.join(p.dirname(app), 'Resources', 'programs') : p.join(app, 'programs')),
    );
  }

  final String folder;

  static final _end = Platform.isWindows ? '.exe' : '';

  String get _helper => p.join(folder, 'oad-device', 'oad-device$_end');

  /// For [Device.helper]: an earphone over Bluetooth.
  List<String> get earphone => [_helper, '--ble'];

  /// For [Device.helper]: the simulated earphone. What it remembers is in the folder it runs in, the project; the
  /// name is relative because a C program on Windows does not understand every character of a path.
  List<String> get simulated => [
    _helper,
    '--practice',
    '--pipe',
    '${_quoted(p.join(folder, 'simulated-earphone$_end'))} --quiet --spool-bytes 65000 --flash-kib 8192 '
        '--state simulated-earphone.bin',
  ];

  /// As a POSIX shell takes it apart; the helper does so on every system.
  static String _quoted(String s) => "'${s.replaceAll("'", "'\"'\"'")}'";
}
