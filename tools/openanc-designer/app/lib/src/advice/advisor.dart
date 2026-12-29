// SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
// SPDX-License-Identifier: Apache-2.0
import 'dart:async';
import 'dart:math' as math;

import 'package:flutter/foundation.dart';

import '../project/project.dart';
import '../project/verification.dart';
import 'advice.dart';
import 'trial.dart';

/// Looks at the results of a project and collects what would make them better. Changes of settings are tried
/// out on a copy first, one after the other, while nothing else is calculated.
class Advisor extends ChangeNotifier {
  Advisor(this.project, {this.trials = true}) {
    project.addListener(_onChange);
    _onChange();
  }

  final Project project;
  final bool trials;

  /// The most important first.
  List<Advice> design = const [], verify = const [];

  /// The settings are left alone for so long before anything is tried out.
  static const pause = Duration(seconds: 1);
  static const most = 3;

  Timer? _timer;
  Object? _seen;
  int _round = 0;
  bool _closed = false;

  void _onChange() {
    if (project.designing) {
      _timer?.cancel();
      _round++;
      _seen = null;
      return;
    }
    final last = project.designs.lastOrNull;
    final now = (
      project.result,
      last,
      last == null ? 0 : project.checks(last, checkedLevel).length,
      last == null ? '' : project.protection(last, checkedLevel).entries.map((e) => '${e.key}${e.value.passes}').join(),
      project.leak?.fitting,
    );
    if (now == _seen) return;
    _seen = now;
    _round++;
    _timer?.cancel();
    design = [?_leak()];
    verify = _measured();
    _notify();
    if (trials && project.result != null) _timer = Timer(pause, () => _tryChanges(_round));
  }

  LeakAdvice? _leak() {
    final leak = project.leak, r = project.result;
    if (leak == null || r == null) return null;
    double reduction(int k) => Outcome.fitting(r, k).reductionDb;
    final fittings = project.measurements[Path.secondary]!.keys.toList()..sort();
    final at = fittings.indexOf(leak.fitting);
    if (at < 0 || at >= r.fittings) return null;
    final least = [for (var k = 0; k < r.fittings; k++) reduction(k)].reduce(math.min);
    return reduction(at) > least ? null : LeakAdvice(leak.fitting, leak.dropDb);
  }

  /// What the checks of the newest design say without calculating anything.
  List<Advice> _measured() {
    final last = project.designs.lastOrNull;
    if (last == null) return const [];
    final checks = project.checks(last, checkedLevel), s = project.settings;
    if (checks.isEmpty) return const [];
    final predicted = [
      for (final (f, db) in project.prediction(last, s.levels.first.name))
        if (f >= 100 && f <= 1000) -db,
    ];
    final reductions = [for (final c in checks) -c.meanDb];
    final worst = checks.reduce((a, b) => a.meanDb > b.meanDb ? a : b);
    final others = [
      for (final c in checks)
        if (c != worst) -c.meanDb,
    ];
    double mean(List<double> v) => v.reduce((a, b) => a + b) / v.length;
    final less = predicted.isEmpty ? 0.0 : mean(predicted) - reductions.reduce(math.max);
    final boost = checks.reduce((a, b) => a.boostDb > b.boostDb ? a : b);
    final noise = checks.map((c) => c.noiseDba ?? 0).reduce(math.max);
    return [
      if (checks.length > 1 && less >= 5)
        WorseAdvice(less)
      else if (others.length > 1 && others.reduce(math.min) + worst.meanDb >= 6)
        OutlierAdvice(worst.fitting, mean(others) + worst.meanDb),
      if (boost.boostDb > s.passBoostDb) BoostAdvice(boost.boostDb, boost.boostHz, s.passBoostDb),
      if (noise > s.passNoiseDba) NoiseAdvice(noise, s.passNoiseDba),
    ];
  }

  Future<void> _tryChanges(int round) async {
    bool over() => round != _round || _closed;
    final s = project.settings, before = Outcome.of(project.result!), last = project.designs.lastOrNull;
    if (last != null) {
      for (final MapEntry(key: test, value: check) in project.protection(last, checkedLevel).entries) {
        if (check.passes) continue;
        final change = Change.margin(s.gainMargin + HowlAdvice.step);
        final after = s.fbSections == 0 ? null : await tryOut(project, change.values);
        if (over()) return;
        if (s.fbSections > 0) verify = [HowlAdvice(test, check, change, before, after), ...verify];
        _notify();
        break; // the other tests ask for the same
      }
    }
    for (final change in Change.worthTrying(s)) {
      if (design.length >= most) return;
      final after = await tryOut(project, change.values);
      if (over()) return;
      final advice = after == null ? null : TrialAdvice.judge(change, before, after, s.passBoostDb);
      if (advice == null) continue;
      design = [...design, advice];
      _notify();
    }
  }

  void _notify() {
    if (!_closed) notifyListeners();
  }

  @override
  void dispose() {
    _closed = true;
    _timer?.cancel();
    project.removeListener(_onChange);
    super.dispose();
  }
}
