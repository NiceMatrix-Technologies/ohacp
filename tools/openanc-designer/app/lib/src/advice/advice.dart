// SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
// SPDX-License-Identifier: Apache-2.0
import '../project/settings.dart';
import '../project/verification.dart';
import 'trial.dart';

/// Something that would make the result better. Only data: the words are in pages/advice_texts.dart.
sealed class Advice {
  const Advice();
}

/// A fitting that leaks, and reduces least.
class LeakAdvice extends Advice {
  const LeakAdvice(this.fitting, this.dropDb);

  final int fitting;
  final double dropDb;
}

enum Setting { feedforwardSections, feedforwardBand, feedback, feedbackSections, feedbackBand, gainMargin }

/// Another value for a setting: [sections], [band] or [db], and what goes into project.ini.
class Change {
  const Change(this.setting, this.values, {this.sections = 0, this.band = (0, 0), this.db = 0});

  final Setting setting;
  final Map<String, String> values;
  final int sections;
  final (double, double) band;
  final double db;

  static const _ffBand = (80.0, 2000.0), _fbBand = (80.0, 800.0);

  static Change _band(Setting setting, String key, (double, double) band) =>
      Change(setting, {key: '${band.$1.round()} ${band.$2.round()}'}, band: band);

  /// What is worth a trial with these settings, the most promising first.
  static List<Change> worthTrying(ProjectSettings s) => [
    if (s.fbSections == 0)
      const Change(Setting.feedback, {'fb_sections': '4', 'music_sections': '3'}, sections: 4)
    else if (s.fbSections < 4)
      const Change(Setting.feedbackSections, {'fb_sections': '4'}, sections: 4),
    if (s.ffSections < 6) const Change(Setting.feedforwardSections, {'ff_sections': '6'}, sections: 6),
    if (s.ffBand != _ffBand) _band(Setting.feedforwardBand, 'ff_band_hz', _ffBand),
    if (s.fbSections > 0 && s.fbBand != _fbBand) _band(Setting.feedbackBand, 'fb_band_hz', _fbBand),
  ];

  static Change margin(double db) => Change(Setting.gainMargin, {'gain_margin_db': '${db.round()}'}, db: db);
}

/// A change that was tried out and helps.
class TrialAdvice extends Advice {
  const TrialAdvice(this.change, this.before, this.after, {required this.limitDb, required this.forBoost});

  /// Null when it does not help enough: either the boost gets within the limit, or there is clearly more
  /// reduction and the boost does not get in the way. For much more reduction it may miss the limit a little:
  /// that can be the next step.
  static TrialAdvice? judge(Change change, Outcome before, Outcome after, double limitDb) {
    final more = after.reductionDb - before.reductionDb;
    final within = before.boostDb > limitDb && after.boostDb <= limitDb && more >= -1;
    final worst = before.boostDb > limitDb ? before.boostDb : limitDb;
    final better = more >= 2 && after.boostDb <= worst || more >= 6 && after.boostDb <= limitDb + 1.5;
    if (!within && !better) return null;
    return TrialAdvice(change, before, after, limitDb: limitDb, forBoost: within);
  }

  final Change change;
  final Outcome before, after;
  final double limitDb;

  /// It is there for the boost, else for the reduction.
  final bool forBoost;

  /// The boost is still above the limit, or only now: something is left to do.
  bool get missesLimit => after.boostDb > limitDb;
}

/// A protection test failed: more gain margin. [after] is null when that could not be tried out.
class HowlAdvice extends Advice {
  const HowlAdvice(this.test, this.check, this.change, this.before, this.after);

  /// So much more gain margin, dB.
  static const step = 3.0;

  final ProtectionTest test;
  final ProtectionCheck check;
  final Change change;
  final Outcome before;
  final Outcome? after;
}

/// Every fitting is measured with less reduction than predicted.
class WorseAdvice extends Advice {
  const WorseAdvice(this.byDb);

  final double byDb;
}

/// One fitting is much worse than the others.
class OutlierAdvice extends Advice {
  const OutlierAdvice(this.fitting, this.byDb);

  final int fitting;
  final double byDb;
}

/// Measured above the limit.
class BoostAdvice extends Advice {
  const BoostAdvice(this.db, this.hz, this.limitDb);

  final double db, hz, limitDb;
}

class NoiseAdvice extends Advice {
  const NoiseAdvice(this.dba, this.limitDba);

  final double dba, limitDba;
}
