// SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
// SPDX-License-Identifier: Apache-2.0
import 'package:material_ui/material_ui.dart';

import '../../i18n/strings.g.dart';
import '../advice/advice.dart';
import '../advice/advisor.dart';
import '../device/device.dart';
import '../format.dart';
import '../project/project.dart';
import '../sound/sound_setup.dart';
import '../theme.dart';
import 'advice_strip.dart';
import 'design_page.dart';
import 'measure_dialog.dart';
import 'measure_page.dart';
import 'model_page.dart';
import 'verify_page.dart';

/// The steps of a project, in the order they are done.
enum WorkStep { model, measure, design, verify }

/// An open project: steps at the left, the page of the chosen one beside them.
class Workspace extends StatefulWidget {
  const Workspace({
    super.key,
    required this.project,
    required this.device,
    required this.sound,
    this.first = WorkStep.measure,
    this.trials = true,
  });

  final Project project;
  final Device device;
  final SoundSetup sound;
  final WorkStep first;

  /// Whether changes are tried out for suggestions.
  final bool trials;

  @override
  State<Workspace> createState() => _WorkspaceState();
}

class _WorkspaceState extends State<Workspace> {
  late WorkStep step = widget.first;
  late final advisor = Advisor(widget.project, trials: widget.trials);

  @override
  void initState() {
    super.initState();
    if (widget.project.canDesign) widget.project.design();
  }

  @override
  void dispose() {
    advisor.dispose();
    super.dispose();
  }

  void _go(WorkStep to) => setState(() => step = to);

  Widget? _advice(List<Advice> advice) => advice.isEmpty ? null : AdviceStrip(advice, onDo: _do);

  void _do(Advice advice) {
    switch (advice) {
      case LeakAdvice(:final fitting):
        MeasureDialog.show(context, widget.project, widget.device, widget.sound, fitting);
      case TrialAdvice(:final change):
        widget.project.change(change.values);
      case HowlAdvice(:final change):
        widget.project.change(change.values);
        _go(WorkStep.design); // to save it as a version
      case WorseAdvice():
        _go(WorkStep.measure);
      case BoostAdvice() || NoiseAdvice():
        _go(WorkStep.design);
      case OutlierAdvice():
        break; // the page has the button
    }
  }

  @override
  Widget build(BuildContext context) => ListenableBuilder(
    listenable: Listenable.merge([widget.project, widget.device, widget.sound, advisor]),
    builder: (context, _) => Scaffold(
      body: Row(
        crossAxisAlignment: CrossAxisAlignment.stretch,
        children: [
          _Steps(widget.project, widget.device, step, _go),
          Expanded(
            child: switch (step) {
              WorkStep.model => ModelPage(widget.project, onNext: () => _go(WorkStep.measure)),
              WorkStep.measure => MeasurePage(widget.project, widget.device, widget.sound),
              WorkStep.design => DesignPage(
                widget.project,
                onNext: () => _go(WorkStep.verify),
                onMeasure: () => _go(WorkStep.measure),
                banner: _advice(advisor.design),
              ),
              WorkStep.verify => VerifyPage(
                widget.project,
                widget.device,
                widget.sound,
                banner: _advice(advisor.verify),
              ),
            },
          ),
        ],
      ),
    ),
  );
}

class _Steps extends StatelessWidget {
  const _Steps(this.project, this.device, this.current, this.onSelected);

  final Project project;
  final Device device;
  final WorkStep current;
  final ValueChanged<WorkStep> onSelected;

  @override
  Widget build(BuildContext context) {
    final t = context.t, s = project.settings;
    final side = sideName(t, s.side);
    final state = device.state == DeviceState.connected
        ? t.app.firmware(version: device.firmware)
        : t.device.disconnected;
    final names = {
      WorkStep.model: t.step.model,
      WorkStep.measure: t.step.measure,
      WorkStep.design: t.step.design,
      WorkStep.verify: t.step.verify,
    };
    final done = {
      WorkStep.model: true,
      WorkStep.measure: project.canDesign && project.nextFitting > Project.wanted,
      WorkStep.design: project.designs.isNotEmpty,
      WorkStep.verify: project.designs.isNotEmpty && project.missing(project.designs.last) == 0,
    };
    final foot = switch (current) {
      WorkStep.model => t.model.foot,
      WorkStep.measure => t.foot.measure,
      WorkStep.design => t.foot.design,
      WorkStep.verify => t.foot.verify,
    };
    return Container(
      width: 200,
      color: Tokens.primary,
      padding: const EdgeInsets.fromLTRB(12, 16, 12, 16),
      child: DefaultTextStyle.merge(
        style: const TextStyle(color: Tokens.textInverse),
        child: Column(
          crossAxisAlignment: CrossAxisAlignment.stretch,
          children: [
            InkWell(
              onTap: () => Navigator.maybePop(context),
              child: Semantics(
                button: true,
                label: t.app.projects,
                child: Text(
                  '‹ ${s.name}',
                  style: const TextStyle(fontSize: 15, fontWeight: FontWeight.w700, height: 1.4),
                ),
              ),
            ),
            Opacity(
              opacity: 0.75,
              child: Text(
                '${t.app.engine(rate: plain(s.rateHz / 1000, 1))}\n${side.isEmpty ? state : '$side · $state'}',
                style: const TextStyle(fontSize: 11.5, height: 1.5),
              ),
            ),
            const SizedBox(height: 14),
            for (final (i, w) in WorkStep.values.indexed)
              _StepTile(i + 1, names[w]!, current: w == current, done: done[w]!, onTap: () => onSelected(w)),
            const Spacer(),
            Opacity(opacity: 0.7, child: Text(foot, style: const TextStyle(fontSize: 11, height: 1.5))),
          ],
        ),
      ),
    );
  }
}

class _StepTile extends StatelessWidget {
  const _StepTile(this.number, this.name, {required this.current, required this.done, required this.onTap});

  final int number;
  final String name;
  final bool current, done;
  final VoidCallback onTap;

  @override
  Widget build(BuildContext context) => Padding(
    padding: const EdgeInsets.only(bottom: 4),
    child: Material(
      color: current ? Tokens.accent : Colors.transparent,
      borderRadius: BorderRadius.circular(8),
      child: InkWell(
        borderRadius: BorderRadius.circular(8),
        onTap: onTap,
        child: Padding(
          padding: const EdgeInsets.all(8),
          child: Row(
            children: [
              Container(
                width: 20,
                height: 20,
                alignment: Alignment.center,
                decoration: BoxDecoration(
                  shape: BoxShape.circle,
                  color: done && !current ? Tokens.success : null,
                  border: done && !current ? null : Border.all(color: Tokens.textInverse.withValues(alpha: 0.7)),
                ),
                child: Text(
                  done && !current ? '✓' : '$number',
                  style: const TextStyle(fontSize: 11, height: 1, color: Tokens.textInverse),
                ),
              ),
              const SizedBox(width: 9),
              Expanded(
                child: Text(
                  name,
                  style: TextStyle(
                    fontSize: 13.5,
                    height: 1.3,
                    fontWeight: current ? FontWeight.w600 : FontWeight.w400,
                    color: Tokens.textInverse.withValues(alpha: current ? 1 : 0.8),
                  ),
                ),
              ),
            ],
          ),
        ),
      ),
    ),
  );
}
