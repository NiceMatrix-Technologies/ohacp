// SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
// SPDX-License-Identifier: Apache-2.0
import 'package:material_ui/material_ui.dart';

import '../../i18n/strings.g.dart';
import '../device/device.dart';
import '../project/project.dart';
import '../project/project_texts.dart';
import '../sound/sound_setup.dart';
import '../theme.dart';
import '../widgets/basics.dart';
import 'import_dialog.dart';
import 'measure_chart.dart';
import 'measure_dialog.dart';
import 'measure_parts.dart';
import 'measure_settings.dart';
import 'open_ear_dialog.dart';

/// Step 2: what has been measured, fitting by fitting.
class MeasurePage extends StatefulWidget {
  const MeasurePage(this.project, this.device, this.sound, {super.key});

  final Project project;
  final Device device;
  final SoundSetup sound;

  @override
  State<MeasurePage> createState() => _MeasurePageState();
}

class _MeasurePageState extends State<MeasurePage> {
  Path path = Path.secondary;

  Project get project => widget.project;

  @override
  Widget build(BuildContext context) {
    final t = context.t;
    return PageFrame(
      title: t.step.measure,
      trailing: DeviceLine(widget.project, widget.device),
      sideLeft: true,
      left: [
        MeasureSettings(widget.sound, simulated: widget.device.simulated),
        _items(t),
      ],
      right: [MeasureChart(project, path, name: pathName(t, path), buttons: _buttons(t))],
    );
  }

  void _measure(int fitting) => MeasureDialog.show(context, project, widget.device, widget.sound, fitting);

  List<Widget> _buttons(Translations t) {
    final leak = path == Path.secondary ? project.leak : null;
    final ear = widget.device.simulated ? null : widget.sound.ear;
    return [
      if (leak != null) ...[
        Button(t.measure.keep, onPressed: () => project.keepLeak(leak.fitting)),
        Button(t.measure.repeat(number: leak.fitting), onPressed: () => _measure(leak.fitting)),
      ],
      Button(t.measure.importFiles, onPressed: () => ImportDialog.show(context, project)),
      if (path == Path.open)
        Button(
          t.measure.openStart,
          primary: true,
          onPressed: ear == null ? null : () => OpenEarDialog.show(context, project, ear, widget.sound.noise),
        )
      else
        Button(
          t.measure.start(number: project.nextFitting),
          primary: true,
          onPressed: () => _measure(project.nextFitting),
        ),
    ];
  }

  Widget _items(Translations t) => Panel(
    title: t.measure.items,
    trailing: Text(t.measure.wanted(count: Project.wanted), style: Styles.hint),
    child: Column(
      children: [
        for (final p in Path.values)
          ItemRow(
            name: pathName(t, p),
            hint: switch (p) {
              Path.secondary => t.measure.secondaryHint,
              Path.primary => t.measure.primaryHint,
              Path.passive => t.measure.passiveHint,
              Path.open => t.measure.openHint,
            },
            dots: _dots(p),
            tag: _tag(t, p),
            selected: p == path,
            onTap: () => setState(() => path = p),
          ),
      ],
    ),
  );

  int _count(Path p) => p.once ? 1 : Project.wanted;

  /// Fittings to look at again: unreadable files, and the one that leaks.
  Set<int> _doubtful(Path p) => {
    for (final e in project.measurements[p]!.entries)
      if (e.value == null) e.key,
    if (p == Path.secondary) ?project.leak?.fitting,
  };

  List<Color> _dots(Path p) {
    final there = project.measurements[p]!, doubtful = _doubtful(p);
    final n = [_count(p), ...there.keys].reduce((a, b) => a > b ? a : b);
    return [
      for (var k = 1; k <= n; k++)
        doubtful.contains(k)
            ? Tokens.warning
            : there.containsKey(k)
            ? Tokens.text
            : Tokens.border,
    ];
  }

  Widget _tag(Translations t, Path p) {
    final doubtful = _doubtful(p).length, missing = _count(p) - project.measurements[p]!.length;
    if (doubtful > 0) return Tag(t.measure.again(count: doubtful), tone: Tone.warning);
    if (missing <= 0) return Tag(t.measure.complete, tone: Tone.good);
    return Tag(p.once ? t.measure.once : t.measure.missing(count: missing));
  }
}
