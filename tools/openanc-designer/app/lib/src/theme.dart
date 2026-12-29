// SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
// SPDX-License-Identifier: Apache-2.0
import 'package:material_ui/material_ui.dart';

/// The tokens of DESIGN.md.
abstract final class Tokens {
  static const primary = Color(0xFF0F172A);
  static const accent = Color(0xFF2563EB);
  static const neutral = Color(0xFFF8FAFC);
  static const surface = Color(0xFFFFFFFF);
  static const text = Color(0xFF0F172A);
  static const textSecondary = Color(0xFF475569);
  static const textInverse = Color(0xFFF8FAFC);
  static const border = Color(0xFFE2E8F0);
  static const success = Color(0xFF16A34A);
  static const warning = Color(0xFFD97706);
  static const danger = Color(0xFFDC2626);

  /// Behind a line that asks for attention.
  static const notice = Color(0xFFFEF3C7);

  /// Curves that are only there to compare with.
  static const muted = Color(0xFF94A3B8);
}

abstract final class Styles {
  static const h1 = TextStyle(fontSize: 21, fontWeight: FontWeight.w700, height: 1.2);
  static const h2 = TextStyle(fontSize: 15, fontWeight: FontWeight.w600, height: 1.3);
  static const body = TextStyle(fontSize: 13, height: 1.5);
  static const label = TextStyle(fontSize: 11.5, fontWeight: FontWeight.w600, height: 1.4, color: Tokens.textSecondary);
  static const hint = TextStyle(fontSize: 11.5, height: 1.5, color: Tokens.textSecondary);
  static const button = TextStyle(fontSize: 13, fontWeight: FontWeight.w600, height: 1.3);
}

ThemeData designerTheme() {
  final scheme = ColorScheme.fromSeed(seedColor: Tokens.accent).copyWith(
    primary: Tokens.accent,
    onPrimary: Tokens.textInverse,
    surface: Tokens.surface,
    onSurface: Tokens.text,
    error: Tokens.danger,
    outline: Tokens.border,
  );
  return ThemeData(
    colorScheme: scheme,
    scaffoldBackgroundColor: Tokens.neutral,
    fontFamily: 'Inter',
    fontFamilyFallback: const ['.AppleSystemUIFont', 'PingFang SC', 'Segoe UI', 'Microsoft YaHei UI'],
    textTheme: const TextTheme(bodyMedium: Styles.body).apply(bodyColor: Tokens.text, displayColor: Tokens.text),
  );
}
