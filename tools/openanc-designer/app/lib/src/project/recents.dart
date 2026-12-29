// SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
// SPDX-License-Identifier: Apache-2.0
import 'dart:convert';
import 'dart:io';

import 'package:path/path.dart' as p;

class RecentProject {
  const RecentProject(this.folder, this.name, this.side, this.opened);

  final String folder, name, side;
  final DateTime opened;
}

/// The projects opened last, newest first; kept in the user's folder for application data.
class Recents {
  Recents(this.file);

  /// Null when the system does not say where such data goes.
  static Recents? ofUser() {
    final e = Platform.environment;
    final base = Platform.isWindows
        ? e['APPDATA']
        : e['HOME'] == null
        ? null
        : p.join(e['HOME']!, 'Library', 'Application Support');
    return base == null ? null : Recents(File(p.join(base, 'OpenANC Designer', 'recent.json')));
  }

  /// The user's copy of the example project.
  String get example => p.join(file.parent.path, 'example');

  static const most = 6;

  final File file;

  /// Without those whose folder is gone.
  List<RecentProject> read() {
    if (!file.existsSync()) return [];
    try {
      return [
        for (final r in (jsonDecode(file.readAsStringSync()) as List).cast<Map<String, dynamic>>())
          if (File(p.join(r['folder'] as String, 'project.ini')).existsSync())
            RecentProject(
              r['folder'] as String,
              r['name'] as String,
              r['side'] as String,
              DateTime.parse(r['opened'] as String),
            ),
      ];
    } on Object {
      return []; // damaged: only a convenience
    }
  }

  void add(RecentProject project) {
    final all = [project, ...read().where((r) => !p.equals(r.folder, project.folder))].take(most);
    try {
      file.parent.createSync(recursive: true);
      file.writeAsStringSync(
        jsonEncode([
          for (final r in all)
            {'folder': r.folder, 'name': r.name, 'side': r.side, 'opened': r.opened.toIso8601String()},
        ]),
      );
    } on FileSystemException {
      // The list stays as it was.
    }
  }
}
