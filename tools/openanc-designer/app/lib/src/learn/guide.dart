// SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
// SPDX-License-Identifier: Apache-2.0
import 'dart:io';

import 'package:flutter/services.dart';
import 'package:markdown/markdown.dart';
import 'package:path/path.dart' as p;

/// The tuning guide (assets/guide/), as a page for the browser.
class Guide {
  static String asset(String language) => 'assets/guide/tuning-guide.${language == 'zh' ? 'zh' : 'en'}.md';

  /// Writes the page and returns its file.
  static Future<String> write(String language, {AssetBundle? assets}) async {
    final text = await (assets ?? rootBundle).loadString(asset(language));
    final file = File(p.join(Directory.systemTemp.path, 'openanc-designer', 'tuning-guide.$language.html'));
    await file.parent.create(recursive: true);
    await file.writeAsString(page(text, language), flush: true);
    return file.path;
  }

  static String page(String text, String language) {
    // Links to other files of the repository lead nowhere here.
    final body = markdownToHtml(
      text,
      extensionSet: ExtensionSet.gitHubWeb,
    ).replaceAllMapped(RegExp(r'<a href="(?!https?:|#)[^"]*">(.*?)</a>', dotAll: true), (m) => m[1]!);
    return '<!doctype html>\n<html lang="$language"><head><meta charset="utf-8"><title>OpenANC Designer</title>'
        '<style>$_style</style></head><body>\n$body\n</body></html>\n';
  }

  static const _style =
      'body{font:16px/1.7 -apple-system,"Segoe UI","PingFang SC","Microsoft YaHei UI",sans-serif;color:#0F172A;'
      'background:#F8FAFC;max-width:900px;margin:32px auto;padding:0 24px}'
      'table{border-collapse:collapse;margin:12px 0}th,td{border:1px solid #E2E8F0;padding:7px 11px;text-align:left;'
      'vertical-align:top}th{background:#E2E8F0}code{background:#E2E8F0;border-radius:4px;padding:1px 5px}'
      'pre{background:#0F172A;color:#F8FAFC;border-radius:10px;padding:14px}pre code{background:none}'
      'blockquote{border-left:4px solid #D97706;margin:16px 0;padding:2px 16px;color:#475569}';
}
