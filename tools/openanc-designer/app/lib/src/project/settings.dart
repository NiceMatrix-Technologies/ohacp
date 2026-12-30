// SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
// SPDX-License-Identifier: Apache-2.0

/// project.ini as the core understands it (oad_app_project()).
class ProjectSettings {
  ProjectSettings(Map<String, dynamic> j)
    : name = j['name'] as String,
      id = j['id'] as String,
      side = j['side'] as String,
      chip = j['chip'] as String,
      mics = j['mics'] as String,
      rateHz = _number(j['rate_hz']),
      grid = _band(j['grid_hz']),
      ffSections = _number(j['ff_sections']).round(),
      ffBand = _band(j['ff_band_hz']),
      fbSections = _number(j['fb_sections']).round(),
      fbBand = _band(j['fb_band_hz']),
      musicSections = _number(j['music_sections']).round(),
      transparencySections = _number(j['transparency_sections']).round(),
      transparencyBand = _band(j['transparency_band_hz']),
      phaseMargin = _number(j['phase_margin_deg']),
      gainMargin = _number(j['gain_margin_db']),
      outsideGainDb = _number(j['outside_gain_db']),
      outLimitDbfs = _number(j['out_limit_dbfs']),
      passReductionDb = _number(j['pass_reduction_db']),
      passBoostDb = _number(j['pass_boost_db']),
      passNoiseDba = _number(j['pass_noise_dba']),
      levels = [
        for (final l in j['levels'] as List) Level((l as Map)['name'] as String, _number(l['ff']), _number(l['fb'])),
      ],
      hasKey = j['key'] as bool;

  final String name, id;

  /// left, right or empty.
  final String side;
  final String chip, mics;
  final double rateHz;
  final int ffSections, fbSections, musicSections, transparencySections;
  final (double, double) ffBand, fbBand, transparencyBand;

  /// What every measurement has to cover, Hz.
  final (double, double) grid;
  final double phaseMargin, gainMargin, outsideGainDb, outLimitDbfs;
  final double passReductionDb, passBoostDb, passNoiseDba;
  final List<Level> levels;
  final bool hasKey;

  static double _number(Object? v) => (v as num).toDouble();
  static (double, double) _band(Object? v) => (_number((v as List)[0]), _number(v[1]));
}

class Level {
  const Level(this.name, this.ff, this.fb);

  /// As in project.ini: strong, medium, ...
  final String name;
  final double ff, fb;
}
