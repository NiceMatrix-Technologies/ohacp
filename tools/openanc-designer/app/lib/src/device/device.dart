// SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
// SPDX-License-Identifier: Apache-2.0
import 'dart:async';
import 'dart:convert';
import 'dart:io';

import 'package:flutter/foundation.dart';
import 'package:path/path.dart' as p;

enum DeviceState { off, searching, binding, connected }

/// Why something with the earphone failed: the code of device/oad_serve.py, or `helper` when that program
/// cannot be started or stopped answering.
class DeviceException implements Exception {
  const DeviceException(this.code, this.detail);

  final String code, detail;

  @override
  String toString() => '$code: $detail';
}

typedef Progress = void Function(bool fetching, double done);

/// The earphone, held by the helper program (device/oad_device.py serve): it speaks the protocol, this only
/// passes on commands and events.
class Device extends ChangeNotifier {
  Device({List<String>? helper}) : helper = helper ?? _bundled();

  /// The program and its first arguments; `serve PROJECT` follows.
  final List<String> helper;

  DeviceState state = DeviceState.off;
  String model = '', firmware = '';
  int? battery;

  /// The design whose parameters are in effect: loaded over this connection.
  ({int design, String what})? loaded;

  /// Why the connection ended or could not be made.
  DeviceException? failure;

  Process? _process;
  Completer<void>? _connecting;
  final _waiting = <int, ({Completer<Map<String, dynamic>> done, Progress? progress})>{};
  int _id = 0;

  /// Next to the app; OAD_DEVICE names another one during development.
  static List<String> _bundled() {
    final other = Platform.environment['OAD_DEVICE'];
    if (other != null) return other.split(' ');
    final name = Platform.isWindows ? 'oad-device.exe' : 'oad-device';
    return [p.join(p.dirname(Platform.resolvedExecutable), name), '--ble'];
  }

  /// Connects to the earphone of the project, and binds it the first time.
  Future<void> connect(String project) async {
    if (_process != null) return _connecting!.future;
    failure = null;
    final connecting = _connecting = Completer<void>();
    connecting.future.ignore(); // an error nobody waits for is in [failure]
    _set(DeviceState.searching);
    try {
      final process = _process = await Process.start(helper.first, [...helper.skip(1), 'serve', project]);
      process.stderr.drain<void>().ignore();
      process.stdin.done.ignore();
      process.stdout
          .transform(utf8.decoder)
          .transform(const LineSplitter())
          .listen(_line, onDone: () => _ended(process));
    } on ProcessException catch (e) {
      _process = null;
      _fail(DeviceException('helper', '$e'));
    }
    return connecting.future;
  }

  /// Runs a command; the names and results are in device/oad_serve.py.
  Future<Map<String, dynamic>> run(String command, {Map<String, Object> values = const {}, Progress? progress}) {
    final id = ++_id;
    final done = Completer<Map<String, dynamic>>();
    if (state != DeviceState.connected) return Future.error(const DeviceException('lost', 'not connected'));
    _waiting[id] = (done: done, progress: progress);
    _process!.stdin.writeln(jsonEncode({'id': id, 'cmd': command, ...values}));
    if (!const {'load', 'protect', 'off'}.contains(command)) return done.future;
    loaded = null;
    return done.future.then((result) {
      if (command != 'off') loaded = (design: values['design']! as int, what: values['what']! as String);
      notifyListeners();
      return result;
    });
  }

  /// Ends the measurement that is running; it answers with the code `cancelled`.
  void stop() => _process?.stdin.writeln(jsonEncode({'cmd': 'stop'}));

  Future<void> disconnect() async {
    final process = _process;
    if (process == null) return;
    await process.stdin.close();
    await process.exitCode.timeout(
      const Duration(seconds: 5),
      onTimeout: () {
        process.kill();
        return -1;
      },
    );
  }

  void _line(String line) {
    final Map<String, dynamic> e;
    try {
      e = jsonDecode(line) as Map<String, dynamic>;
    } on FormatException {
      return;
    }
    switch (e['event']) {
      case 'found':
        model = e['model'] as String;
        firmware = e['firmware'] as String;
        notifyListeners();
      case 'binding':
        _set(DeviceState.binding);
      case 'connected':
        battery = e['battery'] as int?;
        _set(DeviceState.connected);
        _connecting!.complete();
      case 'battery':
        battery = e['battery'] as int?;
        notifyListeners();
      case 'progress':
        _waiting[e['id']]?.progress?.call(e['part'] == 'fetch', (e['done'] as num).toDouble());
      case 'done':
        _waiting.remove(e['id'])?.done.complete(e);
      case 'error':
        final why = DeviceException(e['code'] as String, e['detail'] as String);
        if (e['id'] == null) {
          failure = why;
        } else {
          _waiting.remove(e['id'])?.done.completeError(why);
        }
    }
  }

  void _ended(Process process) {
    if (_process != process) return;
    _process = null;
    final asked = state == DeviceState.off;
    _fail(asked ? null : failure ?? const DeviceException('lost', 'the helper ended'));
  }

  void _fail(DeviceException? why) {
    failure = why;
    final error = why ?? const DeviceException('lost', 'disconnected');
    if (!_connecting!.isCompleted) _connecting!.completeError(error);
    for (final w in _waiting.values) {
      w.done.completeError(error);
    }
    _waiting.clear();
    battery = null;
    loaded = null;
    _set(DeviceState.off);
  }

  void _set(DeviceState s) {
    state = s;
    notifyListeners();
  }

  @override
  void dispose() {
    _process?.kill();
    _process = null;
    super.dispose();
  }
}
