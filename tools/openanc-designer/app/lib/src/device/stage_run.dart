// SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
// SPDX-License-Identifier: Apache-2.0
import 'package:flutter/foundation.dart';

import '../core/oad.dart';
import '../project/project.dart';
import 'device.dart';

enum StageState { waiting, running, done, skipped, failed }

/// Steps of a measurement that belong together, one after the other. After a failure, start() goes on with
/// the one that failed.
abstract class StageRun<S> extends ChangeNotifier {
  StageRun(this.project, this.device, List<S> stages, {Set<S> skipped = const {}})
    : states = {for (final s in stages) s: skipped.contains(s) ? StageState.skipped : StageState.waiting};

  final Project project;

  /// Null when only the ear simulator is needed.
  final Device? device;
  final Map<S, StageState> states;

  /// Of the running stage: 0 to 1, and what is left of the recording; null while it is copied to the computer.
  double done = 0;
  int? secondsLeft;

  /// Code of the failure, for the text: see DeviceException, plus `path` and those of the subclass.
  String? failure;
  String detail = '';
  bool _started = false, _cancelled = false, _closed = false;

  bool get running => states.containsValue(StageState.running);
  bool get finished => states.values.every((s) => s == StageState.done || s == StageState.skipped);
  bool get started => _started;

  /// Before the first stage.
  void prepare() {}

  Future<void> run(S stage);

  Future<void> start() async {
    if (running) return;
    if (!_started) prepare();
    _started = true;
    _cancelled = false;
    failure = null;
    detail = '';
    for (final stage in [...states.keys]) {
      if (states[stage] == StageState.done || states[stage] == StageState.skipped) continue;
      _set(stage, StageState.running);
      try {
        await run(stage);
        _set(stage, StageState.done);
      } on DeviceException catch (e) {
        return _fail(stage, e.code, e.detail);
      } on OadException catch (e) {
        return _fail(stage, 'path', e.detail);
      } finally {
        project.readFiles();
      }
    }
  }

  void stop() {
    _cancelled = true;
    if (running) device?.stop();
  }

  /// stop() was called since the last start().
  @protected
  bool get cancelled => _cancelled;

  /// All stages have to be done again.
  @protected
  void reset() {
    _started = false;
    for (final s in states.keys) {
      if (states[s] != StageState.skipped) states[s] = StageState.waiting;
    }
  }

  /// A command that records for so many seconds; the rest of the time goes into copying.
  @protected
  Future<Map<String, dynamic>> record(String command, int seconds, Map<String, Object> values) async {
    if (_cancelled) throw const DeviceException('cancelled', '');
    return device!.run(
      command,
      values: values,
      progress: (fetching, part) {
        onPhase(fetching);
        done = fetching ? 0.6 + 0.4 * part : 0.6 * part;
        secondsLeft = fetching ? null : ((1 - part) * seconds).ceil();
        _notify();
      },
    );
  }

  /// The earphone records, or has begun to copy; called often.
  @protected
  void onPhase(bool fetching) {}

  /// Progress of something the earphone has no part in.
  @protected
  void report(double part, int seconds) {
    done = part;
    secondsLeft = ((1 - part) * seconds).ceil();
    _notify();
  }

  /// Shows a stage that goes on beside the running one.
  @protected
  void beside(S stage, StageState state) {
    states[stage] = state;
    _notify();
  }

  void _set(S stage, StageState state) {
    states[stage] = state;
    done = 0;
    secondsLeft = null;
    _notify();
  }

  void _fail(S stage, String code, String text) {
    failure = code;
    detail = text;
    _set(stage, StageState.failed);
  }

  void _notify() {
    if (!_closed) notifyListeners();
  }

  @override
  void dispose() {
    _closed = true;
    stop();
    super.dispose();
  }
}
