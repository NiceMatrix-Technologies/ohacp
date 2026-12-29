// SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
// SPDX-License-Identifier: Apache-2.0

/// Changes project.ini and leaves everything else in it alone: comments, order, keys the app does not know.
class ProjectIni {
  ProjectIni(this.text);

  String text;

  /// Sets [key], on its line when there is one, else on a new line.
  void set(String key, String value) {
    final lines = _lines();
    final at = lines.indexWhere((l) => _key(l) == key);
    if (at < 0) {
      lines.add('$key = $value');
    } else {
      lines[at] = '$key = $value${_comment(lines[at])}';
    }
    text = '${lines.join('\n')}\n';
  }

  /// Replaces every line of [key] by one per value, where the first one was.
  void setAll(String key, List<String> values) {
    final lines = _lines();
    var at = lines.indexWhere((l) => _key(l) == key);
    if (at < 0) at = lines.length;
    lines.removeWhere((l) => _key(l) == key);
    lines.insertAll(at, [for (final v in values) '$key = $v']);
    text = '${lines.join('\n')}\n';
  }

  static final _cut = RegExp(r'(^|\s)#');

  List<String> _lines() => (text.endsWith('\n') ? text.substring(0, text.length - 1) : text).split('\n');

  static String? _key(String line) {
    final comment = _cut.firstMatch(line);
    final rest = comment == null ? line : line.substring(0, comment.start);
    final equals = rest.indexOf('=');
    return equals < 0 ? null : rest.substring(0, equals).trim();
  }

  static String _comment(String line) {
    final comment = _cut.firstMatch(line);
    if (comment == null) return line.endsWith('\r') ? '\r' : '';
    final start = line.substring(0, comment.start).trimRight().length;
    return line.substring(start);
  }
}
