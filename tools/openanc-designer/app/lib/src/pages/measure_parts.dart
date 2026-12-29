// SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
// SPDX-License-Identifier: Apache-2.0
import 'package:material_ui/material_ui.dart';

import '../../i18n/strings.g.dart';
import '../device/device.dart';
import '../project/project.dart';
import '../theme.dart';
import '../widgets/basics.dart';
import 'connect_dialog.dart';

/// Text on a yellow ground: something to decide.
class Notice extends StatelessWidget {
  const Notice(this.text, {super.key});

  final String text;

  @override
  Widget build(BuildContext context) => Container(
    margin: const EdgeInsets.only(top: 8),
    padding: const EdgeInsets.symmetric(horizontal: 10, vertical: 7),
    decoration: BoxDecoration(color: const Color(0xFFFEF3C7), borderRadius: BorderRadius.circular(8)),
    child: Text(text, style: Styles.body.copyWith(fontSize: 12, color: const Color(0xFF92400E))),
  );
}

class ItemRow extends StatelessWidget {
  const ItemRow({
    super.key,
    required this.name,
    required this.hint,
    required this.dots,
    required this.tag,
    required this.selected,
    required this.onTap,
  });

  final String name, hint;
  final List<Color> dots;
  final Widget tag;
  final bool selected;
  final VoidCallback onTap;

  @override
  Widget build(BuildContext context) => Semantics(
    button: true,
    selected: selected,
    child: InkWell(
      onTap: onTap,
      borderRadius: BorderRadius.circular(8),
      child: Container(
        padding: const EdgeInsets.symmetric(horizontal: 6, vertical: 6),
        decoration: BoxDecoration(
          color: selected ? Tokens.accent.withValues(alpha: 0.07) : null,
          borderRadius: BorderRadius.circular(8),
        ),
        child: Row(
          children: [
            Expanded(
              child: Column(
                crossAxisAlignment: CrossAxisAlignment.start,
                children: [
                  Text(name, style: Styles.body),
                  Text(hint, style: Styles.hint),
                ],
              ),
            ),
            const SizedBox(width: 6),
            for (final c in dots)
              Container(
                width: 7,
                height: 7,
                margin: const EdgeInsets.only(right: 3),
                decoration: BoxDecoration(color: c, shape: BoxShape.circle),
              ),
            const SizedBox(width: 6),
            tag,
          ],
        ),
      ),
    ),
  );
}

class DeviceLine extends StatelessWidget {
  const DeviceLine(this.project, this.device, {super.key});

  final Project project;
  final Device device;

  @override
  Widget build(BuildContext context) {
    final t = context.t, connected = device.state == DeviceState.connected;
    return Row(
      mainAxisSize: MainAxisSize.min,
      children: [
        Tag(connected ? t.device.connected : t.device.disconnected, tone: connected ? Tone.good : Tone.plain),
        if (connected) ...[
          const SizedBox(width: 8),
          Text(
            [t.device.channel, if (device.battery case final b?) t.device.battery(percent: b)].join(' · '),
            style: Styles.hint,
          ),
        ] else ...[
          const SizedBox(width: 8),
          Button(t.connect.button, primary: true, onPressed: () => ConnectDialog.show(context, project, device)),
        ],
      ],
    );
  }
}
