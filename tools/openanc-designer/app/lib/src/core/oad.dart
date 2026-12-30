// SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
// SPDX-License-Identifier: Apache-2.0

/// The Designer core (../core, C) through FFI. Every call returns the JSON that oad_app.h describes.
library;

import 'dart:convert';
import 'dart:ffi';
import 'dart:isolate';

import 'package:ffi/ffi.dart';

@Native<Pointer<Utf8> Function(Pointer<Utf8>)>(symbol: 'oad_app_project')
external Pointer<Utf8> _project(Pointer<Utf8> dir);

@Native<Pointer<Utf8> Function(Pointer<Utf8>, Int)>(symbol: 'oad_app_design')
external Pointer<Utf8> _design(Pointer<Utf8> dir, int save);

@Native<Pointer<Utf8> Function(Pointer<Utf8>, Pointer<Utf8>)>(symbol: 'oad_app_path')
external Pointer<Utf8> _path(Pointer<Utf8> wav, Pointer<Utf8> csv);

@Native<Pointer<Utf8> Function(Pointer<Utf8>, Pointer<Utf8>, Double, Pointer<Utf8>)>(symbol: 'oad_app_ear_level')
external Pointer<Utf8> _earLevel(Pointer<Utf8> wav, Pointer<Utf8> quiet, double fullScalePa, Pointer<Utf8> csv);

@Native<Pointer<Utf8> Function(Pointer<Utf8>, Pointer<Utf8>)>(symbol: 'oad_app_ear_change')
external Pointer<Utf8> _earChange(Pointer<Utf8> off, Pointer<Utf8> on);

@Native<Pointer<Utf8> Function(Pointer<Utf8>)>(symbol: 'oad_app_ear_tone')
external Pointer<Utf8> _earTone(Pointer<Utf8> wav);

@Native<Pointer<Utf8> Function(Pointer<Utf8>, Int)>(symbol: 'oad_app_look')
external Pointer<Utf8> _look(Pointer<Utf8> file, int meaning);

@Native<Pointer<Utf8> Function(Pointer<Utf8>, Int, Pointer<Utf8>)>(symbol: 'oad_app_import')
external Pointer<Utf8> _import(Pointer<Utf8> file, int meaning, Pointer<Utf8> csv);

@Native<Pointer<Utf8> Function(Pointer<Utf8>)>(symbol: 'oad_app_howl')
external Pointer<Utf8> _howl(Pointer<Utf8> wav);

@Native<Pointer<Utf8> Function(Pointer<Utf8>)>(symbol: 'oad_app_key')
external Pointer<Utf8> _key(Pointer<Utf8> dir);

@Native<Void Function(Pointer<Utf8>)>(symbol: 'oad_app_free')
external void _free(Pointer<Utf8> json);

/// Where a call failed; the app words it, [detail] is English text of the core for whoever looks closer.
enum OadStage { project, measurements, design, export, path, howl, ear, import, key, internal }

class OadException implements Exception {
  const OadException(this.stage, this.detail);

  final OadStage stage;
  final String detail;

  @override
  String toString() => '${stage.name}: $detail';
}

/// The core keeps state in static memory, so calls wait for each other. They run outside the UI isolate: a
/// design takes seconds.
class Oad {
  /// The call that is running or waiting last; null when there is none.
  static Future<void>? _last;

  static Future<Map<String, dynamic>> project(String dir) => _queue(() => _call([dir], (a) => _project(a[0])));

  static Future<Map<String, dynamic>> design(String dir, {bool save = false}) =>
      _queue(() => _call([dir], (a) => _design(a[0], save ? 1 : 0)));

  static Future<Map<String, dynamic>> path(String wav, String csv) =>
      _queue(() => _call([wav, csv], (a) => _path(a[0], a[1])));

  static Future<Map<String, dynamic>> howl(String wav) => _queue(() => _call([wav], (a) => _howl(a[0])));

  /// Levels at the ear simulator; [quiet] is a recording in silence, [fullScalePa] null when not calibrated.
  static Future<Map<String, dynamic>> earLevel(String wav, String csv, {String? quiet, double? fullScalePa}) =>
      _queue(() => _call([wav, quiet ?? '', csv], (a) => _earLevel(a[0], a[1], fullScalePa ?? 0, a[2])));

  static Future<Map<String, dynamic>> earChange(String off, String on) =>
      _queue(() => _call([off, on], (a) => _earChange(a[0], a[1])));

  static Future<Map<String, dynamic>> earTone(String wav) => _queue(() => _call([wav], (a) => _earTone(a[0])));

  /// What a file of other software holds. [meaning]: oad_columns_t, -1 for a guess.
  static Future<Map<String, dynamic>> look(String file, [int meaning = -1]) =>
      _queue(() => _call([file], (a) => _look(a[0], meaning)));

  static Future<void> import(String file, int meaning, String csv) =>
      _queue(() => _call([file, csv], (a) => _import(a[0], meaning, a[1])));

  static Future<void> createKey(String dir) => _queue(() => _call([dir], (a) => _key(a[0])));

  static Future<T> _queue<T>(T Function() work) {
    final before = _last;
    final result = before == null ? Isolate.run(work) : before.then((_) => Isolate.run(work));
    late final Future<void> done;
    done = _last = result.then<void>((_) {}, onError: (_) {}).whenComplete(() {
      if (identical(_last, done)) _last = null;
    });
    return result;
  }

  static Map<String, dynamic> _call(List<String> names, Pointer<Utf8> Function(List<Pointer<Utf8>>) function) {
    final arguments = [for (final n in names) n.toNativeUtf8()];
    try {
      final json = function(arguments);
      if (json == nullptr) throw const OadException(OadStage.internal, 'out of memory');
      final Map<String, dynamic> result;
      try {
        result = jsonDecode(json.toDartString()) as Map<String, dynamic>;
      } finally {
        _free(json);
      }
      if (result['ok'] != true) {
        throw OadException(OadStage.values.byName(result['stage'] as String), result['detail'] as String);
      }
      return result;
    } finally {
      arguments.forEach(malloc.free);
    }
  }
}
