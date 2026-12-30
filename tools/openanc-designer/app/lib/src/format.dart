// SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
// SPDX-License-Identifier: Apache-2.0
import '../i18n/strings.g.dart';

/// Numbers and names as the pages show them.

/// 0.6 as 0.6, 48.0 as 48.
String plain(double v, [int decimals = 2]) {
  final s = v.toStringAsFixed(decimals);
  final cut = s.contains('.') ? s.replaceFirst(RegExp(r'\.?0+$'), '') : s;
  return (cut == '-0' ? '0' : cut).replaceFirst('-', '−');
}

/// Always with one decimal and a real minus sign.
String tenths(double v) => v.toStringAsFixed(1).replaceFirst('-', '−');

String frequency(double hz) => hz >= 1000 ? '${plain(hz / 1000, 1)} kHz' : '${hz.round()} Hz';

String frequencyBand((double, double) band) => '${frequency(band.$1)}–${frequency(band.$2)}';

/// Today with the time, else the day.
String day(Translations t, DateTime at) {
  final now = DateTime.now();
  final days = DateTime(now.year, now.month, now.day).difference(DateTime(at.year, at.month, at.day)).inHours / 24;
  String two(int v) => '$v'.padLeft(2, '0');
  return switch (days.round()) {
    0 => t.start.today(time: '${two(at.hour)}:${two(at.minute)}'),
    1 => t.start.yesterday,
    _ => '${at.year}-${two(at.month)}-${two(at.day)}',
  };
}

/// Names of levels that are known; others appear as they are in project.ini.
String levelName(Translations t, String name) => switch (name) {
  'strong' => t.level.strong,
  'medium' => t.level.medium,
  'weak' => t.level.weak,
  'wind' => t.level.wind,
  'full' => t.level.full,
  _ => name,
};

String sideName(Translations t, String side) => switch (side) {
  'left' => t.app.left,
  'right' => t.app.right,
  _ => '',
};
