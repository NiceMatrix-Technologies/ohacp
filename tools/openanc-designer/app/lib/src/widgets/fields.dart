// SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
// SPDX-License-Identifier: Apache-2.0
import 'package:flutter/services.dart';
import 'package:material_ui/material_ui.dart';

import '../theme.dart';
import 'basics.dart';

InputDecoration _decoration({String? hint, String? unit, bool wrong = false}) {
  OutlineInputBorder border(Color c) => OutlineInputBorder(
    borderRadius: BorderRadius.circular(9),
    borderSide: BorderSide(color: c),
  );
  return InputDecoration(
    isDense: true,
    filled: true,
    fillColor: Tokens.surface,
    hintText: hint,
    hintStyle: Styles.body.copyWith(color: Tokens.muted),
    suffixText: unit,
    suffixStyle: Styles.body.copyWith(color: Tokens.textSecondary),
    contentPadding: const EdgeInsets.symmetric(horizontal: 10, vertical: 10),
    enabledBorder: border(wrong ? Tokens.danger : Tokens.border),
    focusedBorder: border(wrong ? Tokens.danger : Tokens.accent),
  );
}

/// A text of project.ini. [onSaved] gets it when the field is left or Enter is pressed, if it changed.
class TextEntry extends StatefulWidget {
  const TextEntry({
    super.key,
    required this.label,
    required this.value,
    required this.onSaved,
    this.hint,
    this.required = false,
    this.maxBytes = 63,
  });

  final String label, value;
  final ValueChanged<String> onSaved;
  final String? hint;
  final bool required;
  final int maxBytes;

  @override
  State<TextEntry> createState() => _TextEntryState();
}

class _TextEntryState extends State<TextEntry> {
  late final _text = TextEditingController(text: widget.value);
  late final _focus = FocusNode()..addListener(_left);
  bool _wrong = false;

  void _left() {
    if (!_focus.hasFocus) _save();
  }

  void _save() {
    // What the project file cannot hold (oad_project_keys.c) does not get in at all.
    final v = _text.text.trim();
    if (widget.required && v.isEmpty) return setState(() => _wrong = true);
    setState(() => _wrong = false);
    if (v != widget.value) widget.onSaved(v);
  }

  @override
  void dispose() {
    _focus.dispose();
    _text.dispose();
    super.dispose();
  }

  @override
  Widget build(BuildContext context) => Labelled(
    widget.label,
    TextField(
      controller: _text,
      focusNode: _focus,
      style: Styles.body,
      onSubmitted: (_) => _save(),
      inputFormatters: [FilteringTextInputFormatter.deny(RegExp(r'[*/\\"|#\n]')), _MaxBytes(widget.maxBytes)],
      decoration: _decoration(hint: widget.hint, wrong: _wrong),
    ),
  );
}

class _MaxBytes extends TextInputFormatter {
  _MaxBytes(this.most);

  final int most;

  @override
  TextEditingValue formatEditUpdate(TextEditingValue old, TextEditingValue now) {
    var bytes = 0;
    for (final r in now.text.runes) {
      bytes += r < 0x80
          ? 1
          : r < 0x800
          ? 2
          : r < 0x10000
          ? 3
          : 4;
    }
    return bytes <= most ? now : old;
  }
}

/// A number with its range; outside of it the field turns red and nothing is saved.
class NumberEntry extends StatefulWidget {
  const NumberEntry({
    super.key,
    required this.label,
    required this.value,
    required this.low,
    required this.high,
    required this.onSaved,
    this.unit,
    this.live = false,
    this.rangeText,
  });

  final String label;
  final double value, low, high;
  final ValueChanged<double?> onSaved;
  final String? unit;

  /// Reports every change, null while it is not valid (dialogs); otherwise only when the field is left.
  final bool live;
  final String? rangeText;

  @override
  State<NumberEntry> createState() => _NumberEntryState();
}

class _NumberEntryState extends State<NumberEntry> {
  late final _text = TextEditingController(text: _plain(widget.value));
  late final _focus = FocusNode()..addListener(_left);
  bool _wrong = false;

  static String _plain(double v) => v == v.roundToDouble() ? '${v.round()}' : '$v';

  double? get _value {
    final v = double.tryParse(_text.text.trim().replaceFirst('−', '-').replaceFirst(',', '.'));
    return v != null && v >= widget.low && v <= widget.high ? v : null;
  }

  void _left() {
    if (!_focus.hasFocus && !widget.live) _save();
  }

  void _save() {
    final v = _value;
    setState(() => _wrong = v == null);
    if (widget.live || (v != null && v != widget.value)) widget.onSaved(v);
  }

  @override
  void dispose() {
    _focus.dispose();
    _text.dispose();
    super.dispose();
  }

  @override
  Widget build(BuildContext context) => Labelled(
    widget.label,
    Column(
      crossAxisAlignment: CrossAxisAlignment.stretch,
      children: [
        TextField(
          controller: _text,
          focusNode: _focus,
          style: Styles.body,
          onSubmitted: (_) => _save(),
          onChanged: widget.live ? (_) => _save() : null,
          inputFormatters: [FilteringTextInputFormatter.allow(RegExp(r'[0-9.,\-−]'))],
          decoration: _decoration(unit: widget.unit, wrong: _wrong),
        ),
        if (_wrong && widget.rangeText != null)
          Text(widget.rangeText!, style: Styles.hint.copyWith(color: Tokens.danger)),
      ],
    ),
  );
}

/// A list to choose from. [label] is above it; without one it is as small as a table cell.
class Choice<T> extends StatelessWidget {
  const Choice({super.key, this.label, required this.options, required this.value, required this.onSelected});

  final String? label;
  final Map<T, String> options;
  final T value;
  final ValueChanged<T>? onSelected;

  @override
  Widget build(BuildContext context) {
    final small = label == null;
    final box = InputDecorator(
      decoration: _decoration().copyWith(
        contentPadding: EdgeInsets.symmetric(horizontal: small ? 7 : 10, vertical: small ? 3 : 8),
      ),
      child: DropdownButtonHideUnderline(
        child: DropdownButton<T>(
          isDense: true,
          isExpanded: true,
          value: value,
          iconSize: small ? 18 : 24,
          style: DefaultTextStyle.of(context).style.merge(small ? Styles.body.copyWith(fontSize: 12) : Styles.body),
          items: [
            for (final e in options.entries)
              DropdownMenuItem(
                value: e.key,
                child: Text(e.value, overflow: TextOverflow.ellipsis),
              ),
          ],
          onChanged: onSelected == null ? null : (v) => v is T ? onSelected!(v) : null,
        ),
      ),
    );
    return small ? box : Labelled(label!, box);
  }
}
