// SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
// SPDX-License-Identifier: Apache-2.0

/// The sound devices of the computer (../../../sound, C) through FFI.
@DefaultAsset('package:openanc_designer/src/core/oad.dart')
library;

import 'dart:convert';
import 'dart:ffi';
import 'dart:io';
import 'dart:typed_data';

import 'package:ffi/ffi.dart';
import 'package:flutter/services.dart';

import '../device/device.dart';

@Native<Pointer<Utf8> Function()>(symbol: 'oad_sound_devices')
external Pointer<Utf8> _devices();
@Native<Void Function(Pointer<Utf8>)>(symbol: 'oad_app_free')
external void _free(Pointer<Utf8> json);
@Native<Int32 Function(Pointer<Utf8>, Int32)>(symbol: 'oad_sound_listen')
external int _listen(Pointer<Utf8> id, int channel);
@Native<Int32 Function(Pointer<Double>, Pointer<Double>)>(symbol: 'oad_sound_meter')
external int _meter(Pointer<Double> power, Pointer<Double> peak);
@Native<Int32 Function()>(symbol: 'oad_sound_keep')
external int _keep();
@Native<Int32 Function(Pointer<Utf8>, Int32)>(symbol: 'oad_sound_save')
external int _save(Pointer<Utf8> wav, int trimMs);
@Native<Void Function()>(symbol: 'oad_sound_deafen')
external void _deafen();
@Native<Int32 Function(Pointer<Utf8>, Pointer<Int16>, Int32)>(symbol: 'oad_sound_play')
external int _play(Pointer<Utf8> id, Pointer<Int16> samples, int count);
@Native<Int32 Function()>(symbol: 'oad_sound_playing')
external int _playing();
@Native<Void Function()>(symbol: 'oad_sound_silence')
external void _silence();

class SoundDevice {
  const SoundDevice(this.id, this.name, this.channels, {this.standard = false});

  final String id, name;
  final int channels;

  /// What the system uses when nothing else is chosen.
  final bool standard;
}

typedef SoundDevices = ({List<SoundDevice> inputs, List<SoundDevice> outputs});

/// One microphone and one loudspeaker at a time. What fails throws a [DeviceException] with `sound_lost`,
/// `ear_denied` or `sound`. Tests have a sound card of their own.
abstract class SoundCard {
  const SoundCard();

  factory SoundCard.ofSystem() = _SystemSound;

  SoundDevices devices();

  /// Asks the user the first time (macOS); false when microphones are not allowed.
  Future<bool> mayListen();
  void listen(String id, int channel);

  /// Mean square and largest sample since the last call; 1 = full scale.
  ({double power, double peak}) meter();
  void keep();

  /// Without [trimMs] at both ends.
  void save(String wav, {int trimMs = 0});
  void deafen();

  /// Again and again, 48 kHz.
  void play(String id, Int16List samples);

  /// Throws when the loudspeaker is gone.
  void checkPlaying();
  void silence();
}

class _SystemSound extends SoundCard {
  static const _system = MethodChannel('openanc_designer/system');

  static void _check(int code) {
    if (code == 0) return;
    throw DeviceException(switch (code) {
      -1 || -3 => 'sound_lost',
      -2 => 'ear_denied',
      _ => 'sound',
    }, 'sound $code');
  }

  static T _text<T>(String s, T Function(Pointer<Utf8>) use) {
    final p = s.toNativeUtf8();
    try {
      return use(p);
    } finally {
      malloc.free(p);
    }
  }

  @override
  SoundDevices devices() {
    final json = _devices();
    if (json == nullptr) return (inputs: const [], outputs: const []);
    try {
      final all = jsonDecode(json.toDartString()) as Map<String, dynamic>;
      List<SoundDevice> list(String key) => [
        for (final d in (all[key] as List).cast<Map<String, dynamic>>())
          SoundDevice(
            d['id'] as String,
            d['name'] as String,
            (d['channels'] as num).toInt(),
            standard: d['standard'] as bool,
          ),
      ];
      return (inputs: list('inputs'), outputs: list('outputs'));
    } finally {
      _free(json);
    }
  }

  @override
  Future<bool> mayListen() async => !Platform.isMacOS || await _system.invokeMethod<bool>('mayListen') == true;

  @override
  void listen(String id, int channel) => _check(_text(id, (p) => _listen(p, channel)));

  @override
  ({double power, double peak}) meter() => using((arena) {
    final power = arena<Double>(), peak = arena<Double>();
    _check(_meter(power, peak));
    return (power: power.value, peak: peak.value);
  });

  @override
  void keep() => _check(_keep());

  @override
  void save(String wav, {int trimMs = 0}) => _check(_text(wav, (p) => _save(p, trimMs)));

  @override
  void deafen() => _deafen();

  @override
  void play(String id, Int16List samples) => using((arena) {
    final p = arena<Int16>(samples.length);
    p.asTypedList(samples.length).setAll(0, samples);
    _check(_text(id, (name) => _play(name, p, samples.length)));
  });

  @override
  void checkPlaying() => _check(_playing());

  @override
  void silence() => _silence();
}
