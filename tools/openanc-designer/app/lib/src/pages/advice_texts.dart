// SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
// SPDX-License-Identifier: Apache-2.0
import '../../i18n/strings.g.dart';
import '../advice/advice.dart';
import '../format.dart';
import '../project/verification.dart';

/// The words of an [Advice]: what was seen, why and what to do, the label of its button, and one line for the
/// strip above the page.
({String title, String text, String button, String short}) adviceWords(Translations t, Advice advice) {
  final a = t.advice;
  ({String title, String text, String button, String short}) words(
    String title,
    String text,
    String button, [
    String? short,
  ]) => (title: title, text: text, button: button, short: short ?? a.sentence(title: title));

  switch (advice) {
    case LeakAdvice(:final fitting, :final dropDb):
      return words(
        a.leakTitle(number: fitting),
        a.leakText(drop: dropDb.round()),
        t.measure.repeat(number: fitting),
        a.leakShort(number: fitting),
      );
    case TrialAdvice(:final change, :final before, :final after, :final limitDb, :final forBoost, :final missesLimit):
      final percent = before.macPerSecond <= 0 ? 0 : ((after.macPerSecond / before.macPerSecond - 1) * 100).round();
      final load = percent < 5 ? '' : a.loadMore(percent: percent);
      final from = before.reductionDb.round(), to = after.reductionDb.round();
      final what = _change(a, change);
      return words(
        forBoost ? a.within(change: what) : a.better(change: what),
        forBoost
            ? a.withinText(
                frequency: frequency(before.boostHz),
                from: tenths(before.boostDb),
                to: tenths(after.boostDb),
                limit: plain(limitDb),
                reduction: from == to ? a.reductionSame : a.reductionChanged(from: from, to: to),
                load: load,
              )
            : missesLimit
            ? a.betterOver(from: from, to: to, boost: tenths(after.boostDb), limit: plain(limitDb), load: load)
            : a.betterText(from: from, to: to, boost: tenths(after.boostDb), load: load),
        _button(a, change),
      );
    case HowlAdvice(:final test, :final check, :final change, :final before, :final after):
      final when = switch (test) {
        ProtectionTest.cupped => a.howlCupped,
        ProtectionTest.pulled => a.howlPulled,
        ProtectionTest.impact => a.howlImpact,
        ProtectionTest.blocked => a.howlBlocked,
      };
      final title = check.howls ? a.howled(when: when, ms: check.longestMs.round()) : a.heard(when: when);
      final less = after == null ? 0 : (before.reductionDb - after.reductionDb).round();
      final trial = after == null
          ? ''
          : less < 1
          ? a.trialSame
          : a.trialLess(db: less);
      final db = plain(change.db);
      return words(
        title,
        a.howlText(from: plain(change.db - HowlAdvice.step), to: db, trial: trial).trim(),
        a.changeTo(value: '$db dB'),
        a.howlShort(title: title, db: db, trial: trial).trim(),
      );
    case WorseAdvice(:final byDb):
      return words(a.worseTitle(db: byDb.round()), a.worseText, a.goMeasure);
    case OutlierAdvice(:final fitting, :final byDb):
      return words(a.outlierTitle(number: fitting, db: byDb.round()), a.outlierText, '');
    case BoostAdvice(:final db, :final hz, :final limitDb):
      return words(
        a.boostTitle,
        a.boostText(frequency: frequency(hz), db: tenths(db), limit: plain(limitDb)),
        a.goDesign,
      );
    case NoiseAdvice(:final dba, :final limitDba):
      return words(a.noiseTitle, a.noiseText(db: tenths(dba), limit: plain(limitDba)), a.goDesign);
  }
}

String _change(Translations$advice$en a, Change c) => switch (c.setting) {
  Setting.feedforwardSections => a.feedforwardSections(count: c.sections),
  Setting.feedforwardBand => a.feedforwardBand(band: frequencyBand(c.band)),
  Setting.feedback => a.feedback,
  Setting.feedbackSections => a.feedbackSections(count: c.sections),
  Setting.feedbackBand => a.feedbackBand(band: frequencyBand(c.band)),
  Setting.gainMargin => '',
};

String _button(Translations$advice$en a, Change c) => switch (c.setting) {
  Setting.feedforwardSections || Setting.feedbackSections => a.changeTo(value: a.sections(count: c.sections)),
  Setting.feedforwardBand || Setting.feedbackBand => a.changeTo(value: frequencyBand(c.band)),
  Setting.feedback => a.useFeedback,
  Setting.gainMargin => a.changeTo(value: '${plain(c.db)} dB'),
};
