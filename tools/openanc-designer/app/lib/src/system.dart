// SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
// SPDX-License-Identifier: Apache-2.0
import 'dart:io';

/// Shows a file or folder in Finder or Explorer; without [select] it is opened.
void showInSystem(String path, {bool select = false}) {
  if (Platform.isWindows) {
    final name = path.replaceAll('/', r'\');
    Process.run('explorer.exe', [select ? '/select,$name' : name]).ignore();
  } else {
    Process.run('/usr/bin/open', [if (select) '-R', path]).ignore();
  }
}
