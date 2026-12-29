// SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
// SPDX-License-Identifier: Apache-2.0
import 'package:material_ui/material_ui.dart';

import '../theme.dart';

/// A white card with an optional title line.
class Panel extends StatelessWidget {
  const Panel({super.key, this.title, this.subtitle, this.trailing, required this.child});

  final String? title, subtitle;
  final Widget? trailing;
  final Widget child;

  @override
  Widget build(BuildContext context) => Container(
    padding: const EdgeInsets.fromLTRB(14, 12, 14, 12),
    decoration: BoxDecoration(
      color: Tokens.surface,
      border: Border.all(color: Tokens.border),
      borderRadius: BorderRadius.circular(14),
    ),
    child: Column(
      crossAxisAlignment: CrossAxisAlignment.stretch,
      children: [
        if (title != null)
          Padding(
            padding: const EdgeInsets.only(bottom: 8),
            child: Row(
              crossAxisAlignment: CrossAxisAlignment.start,
              children: [
                Expanded(
                  child: Column(
                    crossAxisAlignment: CrossAxisAlignment.start,
                    children: [
                      Text(title!, style: Styles.h2),
                      if (subtitle != null) Text(subtitle!, style: Styles.hint),
                    ],
                  ),
                ),
                if (trailing != null) Padding(padding: const EdgeInsets.only(left: 8), child: trailing),
              ],
            ),
          ),
        child,
      ],
    ),
  );
}

enum Tone { good, warning, bad, plain }

class Tag extends StatelessWidget {
  const Tag(this.text, {super.key, this.tone = Tone.plain});

  final String text;
  final Tone tone;

  @override
  Widget build(BuildContext context) => Container(
    padding: const EdgeInsets.symmetric(horizontal: 7, vertical: 3),
    decoration: BoxDecoration(
      color: switch (tone) {
        Tone.good => Tokens.success,
        Tone.warning => Tokens.warning,
        Tone.bad => Tokens.danger,
        Tone.plain => Tokens.surface,
      },
      border: tone == Tone.plain ? Border.all(color: Tokens.border) : null,
      borderRadius: BorderRadius.circular(6),
    ),
    child: Text(
      text,
      style: TextStyle(
        fontSize: 11,
        fontWeight: FontWeight.w600,
        height: 1.3,
        color: switch (tone) {
          Tone.plain => Tokens.textSecondary,
          Tone.bad => Tokens.textInverse,
          _ => Tokens.text,
        },
      ),
    ),
  );
}

/// "Name ........ value". The value gets the room it needs, up to two thirds.
class Fact extends StatelessWidget {
  const Fact(this.name, this.value, {super.key});

  final String name, value;

  @override
  Widget build(BuildContext context) => Padding(
    padding: const EdgeInsets.symmetric(vertical: 2),
    child: LayoutBuilder(
      builder: (context, box) => Row(
        crossAxisAlignment: CrossAxisAlignment.start,
        children: [
          Expanded(
            child: Text(name, style: Styles.body.copyWith(color: Tokens.textSecondary)),
          ),
          const SizedBox(width: 12),
          ConstrainedBox(
            constraints: BoxConstraints(maxWidth: box.maxWidth * 2 / 3),
            child: Text(
              value,
              style: Styles.body.copyWith(fontWeight: FontWeight.w500),
              textAlign: TextAlign.end,
            ),
          ),
        ],
      ),
    ),
  );
}

class Button extends StatelessWidget {
  const Button(this.text, {super.key, this.onPressed, this.primary = false, this.small = false});

  final String text;
  final VoidCallback? onPressed;
  final bool primary, small;

  @override
  Widget build(BuildContext context) {
    final style = ButtonStyle(
      textStyle: WidgetStatePropertyAll(DefaultTextStyle.of(context).style.merge(Styles.button)),
      padding: WidgetStatePropertyAll(EdgeInsets.symmetric(horizontal: small ? 10 : 14, vertical: small ? 5 : 11)),
      minimumSize: WidgetStatePropertyAll(Size(0, small ? 26 : 36)),
      tapTargetSize: MaterialTapTargetSize.shrinkWrap,
      elevation: const WidgetStatePropertyAll(0),
      shape: WidgetStatePropertyAll(RoundedRectangleBorder(borderRadius: BorderRadius.circular(10))),
      side: WidgetStateProperty.resolveWith(
        (s) => primary || s.contains(WidgetState.disabled) ? BorderSide.none : const BorderSide(color: Tokens.border),
      ),
      backgroundColor: WidgetStateProperty.resolveWith(
        (s) => s.contains(WidgetState.disabled) ? Tokens.border : (primary ? Tokens.accent : Tokens.surface),
      ),
      foregroundColor: WidgetStateProperty.resolveWith(
        (s) => s.contains(WidgetState.disabled) ? Tokens.textSecondary : (primary ? Tokens.textInverse : Tokens.text),
      ),
    );
    return FilledButton(
      style: style,
      onPressed: onPressed,
      child: Text(text, textAlign: TextAlign.center),
    );
  }
}

/// One choice of a few, side by side, each as wide as its text needs. [selected] null: none of them.
class Segments<T> extends StatelessWidget {
  const Segments({super.key, required this.options, required this.selected, this.onSelected, this.disabled = const {}});

  final Map<T, String> options;
  final T? selected;
  final ValueChanged<T>? onSelected;
  final Set<T> disabled;

  @override
  Widget build(BuildContext context) => Container(
    clipBehavior: Clip.antiAlias,
    decoration: BoxDecoration(
      color: Tokens.surface,
      border: Border.all(color: Tokens.border),
      borderRadius: BorderRadius.circular(9),
    ),
    child: Row(
      children: [
        for (final e in options.entries)
          Expanded(
            flex: e.value.length + 4,
            child: Semantics(
              button: true,
              selected: e.key == selected,
              enabled: !disabled.contains(e.key) && onSelected != null,
              child: InkWell(
                onTap: disabled.contains(e.key) || onSelected == null ? null : () => onSelected!(e.key),
                child: Container(
                  color: e.key == selected ? Tokens.accent : null,
                  padding: const EdgeInsets.symmetric(horizontal: 6, vertical: 7),
                  alignment: Alignment.center,
                  child: FittedBox(
                    fit: BoxFit.scaleDown,
                    child: Text(
                      e.value,
                      maxLines: 1,
                      style: TextStyle(
                        fontSize: 12,
                        height: 1.3,
                        fontWeight: e.key == selected ? FontWeight.w600 : FontWeight.w400,
                        color: e.key == selected
                            ? Tokens.textInverse
                            : disabled.contains(e.key)
                            ? Tokens.muted
                            : Tokens.textSecondary,
                      ),
                    ),
                  ),
                ),
              ),
            ),
          ),
      ],
    ),
  );
}

class Labelled extends StatelessWidget {
  const Labelled(this.label, this.child, {super.key});

  final String label;
  final Widget child;

  @override
  Widget build(BuildContext context) => Column(
    crossAxisAlignment: CrossAxisAlignment.stretch,
    children: [
      Text(label, style: Styles.label),
      const SizedBox(height: 4),
      child,
    ],
  );
}

/// The page frame: title with something at its right, then two columns, one of them [side] wide with the
/// [actions] at its foot. Every column scrolls when the window is low.
class PageFrame extends StatelessWidget {
  const PageFrame({
    super.key,
    required this.title,
    this.trailing,
    this.banner,
    required this.left,
    required this.right,
    this.sideLeft = false,
    this.side = 330,
    this.actions = const [],
  });

  final String title;
  final Widget? trailing;

  /// Over the whole width, below the title.
  final Widget? banner;
  final List<Widget> left, right;

  /// The narrow column is the left one.
  final bool sideLeft;
  final double side;
  final List<Widget> actions;

  @override
  Widget build(BuildContext context) {
    Widget column(List<Widget> children) => SingleChildScrollView(
      child: Column(
        crossAxisAlignment: CrossAxisAlignment.stretch,
        children: [
          for (final (i, c) in children.indexed)
            Padding(
              padding: EdgeInsets.only(top: i == 0 ? 0 : 12),
              child: c,
            ),
        ],
      ),
    );
    final narrow = SizedBox(
      width: side,
      child: Column(
        crossAxisAlignment: CrossAxisAlignment.stretch,
        children: [
          Expanded(child: column(sideLeft ? left : right)),
          if (actions.isNotEmpty)
            Padding(
              padding: const EdgeInsets.only(top: 12),
              child: Wrap(alignment: WrapAlignment.end, spacing: 8, runSpacing: 8, children: actions),
            ),
        ],
      ),
    );
    final wide = Expanded(child: column(sideLeft ? right : left));
    return Padding(
      padding: const EdgeInsets.fromLTRB(18, 16, 18, 16),
      child: Column(
        children: [
          SizedBox(
            height: 38,
            child: Row(
              children: [
                Expanded(child: Text(title, style: Styles.h1)),
                ?trailing,
              ],
            ),
          ),
          const SizedBox(height: 12),
          if (banner != null) ...[banner!, const SizedBox(height: 12)],
          Expanded(
            child: Row(
              crossAxisAlignment: CrossAxisAlignment.stretch,
              children: sideLeft
                  ? [narrow, const SizedBox(width: 12), wide]
                  : [wide, const SizedBox(width: 12), narrow],
            ),
          ),
        ],
      ),
    );
  }
}
