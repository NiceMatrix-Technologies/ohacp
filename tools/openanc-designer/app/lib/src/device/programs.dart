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

  /// For [Device.helper]: the simulated earphone; what it remembers is kept in [project].
  List<String> simulated(String project) {
    final program = p.join(folder, 'simulated-earphone$_end'), state = p.join(project, 'simulated-earphone.bin');
    return [
      _helper,
      '--practice',
      '--pipe',
      '${_quoted(program)} --quiet --spool-bytes 65000 --flash-kib 8192 --state ${_quoted(state)}',
    ];
  }

  /// As a POSIX shell takes it apart; the helper does so on every system.
  static String _quoted(String s) => "'${s.replaceAll("'", "'\"'\"'")}'";
}
