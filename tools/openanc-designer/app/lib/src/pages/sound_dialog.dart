// SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
// SPDX-License-Identifier: Apache-2.0
import 'dart:async';
import 'dart:io';
import 'dart:math' as math;

import 'package:material_ui/material_ui.dart';
import 'package:path/path.dart' as p;

import '../../i18n/strings.g.dart';
import '../core/oad.dart';
import '../device/device.dart';
import '../device/device_texts.dart';
import '../format.dart';
import '../sound/ear_microphone.dart';
import '../sound/sound_card.dart';
import '../sound/sound_setup.dart';
import '../theme.dart';
import '../widgets/basics.dart';
import '../widgets/dialog_frame.dart';
import '../widgets/fields.dart';
import 'measure_parts.dart';

/// Which microphone and loudspeaker the measurements use, with a level meter, a trial of the noise and the
/// calibration.
class SoundDialog extends StatefulWidget {
  const SoundDialog(this.sound, {super.key});

  final SoundSetup sound;

  static Future<void> show(BuildContext context, SoundSetup sound) =>
      showDialog<void>(context: context, barrierDismissible: false, builder: (_) => SoundDialog(sound));

  @override
  State<SoundDialog> createState() => _SoundDialogState();
}

class _SoundDialogState extends State<SoundDialog> {
  static const _toneSeconds = 3;

  late EarInput? _input = widget.sound.input;
  late ({String id, String name})? _output = widget.sound.output;
  late Calibration? _calibration = widget.sound.calibration;
  int _calibrator = 94;

  SoundDevices _devices = (inputs: const [], outputs: const []);
  Timer? _timer;
  int _ticks = 0;

  /// Mean square since the last picture; null while nothing is heard.
  double? _power;
  bool _playing = false, _calibrating = false, _noTone = false;
  String? _problem;

  SoundCard get _card => widget.sound.card;

  @override
  void initState() {
    super.initState();
    _devices = _card.devices();
    _calibrator = _calibration?.db.round() ?? 94;
    _timer = Timer.periodic(const Duration(milliseconds: 100), (_) => _tick());
    _listen();
  }

  @override
  void dispose() {
    _timer?.cancel();
    _card
      ..deafen()
      ..silence();
    super.dispose();
  }

  Future<void> _listen() async {
    _card.deafen();
    setState(() {
      _power = null;
      _problem = null;
    });
    final input = _input;
    if (input == null) return;
    try {
      await EarMicrophone(_card, input, null).open();
      if (!mounted || !identical(input, _input)) _card.deafen();
    } on DeviceException catch (e) {
      if (mounted) setState(() => _problem = e.code);
    }
  }

  void _tick() {
    if (++_ticks % 20 == 0) _lookForDevices();
    if (_input == null || _problem != null) return;
    try {
      final power = _card.meter().power;
      if (!_calibrating) setState(() => _power = power);
    } on DeviceException {
      // Not open yet, or unplugged: the list of devices tells.
      if (_power != null) setState(() => _power = null);
    }
  }

  /// Devices come and go. One that is back is used again.
  void _lookForDevices() {
    final now = _card.devices();
    String ids(SoundDevices d) => [
      for (final e in [...d.inputs, ...d.outputs]) e.id,
    ].join(' ');
    if (ids(now) == ids(_devices)) return;
    setState(() => _devices = now);
    _listen();
  }

  void _choose(EarInput? input) {
    setState(() {
      _input = input;
      _calibration = null; // it was for the other one
      _noTone = false;
    });
    _listen();
  }

  void _tryOut() {
    try {
      _playing ? _card.silence() : widget.sound.noiseOn(_output?.id ?? '').start();
      setState(() => _playing = !_playing);
    } on DeviceException catch (e) {
      setState(() => _problem = e.code);
    }
  }

  Future<void> _calibrate() async {
    final folder = Directory.systemTemp.createTempSync('oad-tone'), wav = p.join(folder.path, 'tone.wav');
    setState(() {
      _calibrating = true;
      _noTone = false;
    });
    try {
      await EarMicrophone(_card, _input!, null).record(wav, _toneSeconds, cancelled: () => !mounted);
      final rms = ((await Oad.earTone(wav))['rms'] as num).toDouble();
      if (mounted) setState(() => _calibration = Calibration(_calibrator.toDouble(), rms, DateTime.now()));
    } on OadException {
      if (mounted) setState(() => _noTone = true);
    } on DeviceException catch (e) {
      if (mounted) setState(() => _problem = e.code);
    } finally {
      folder.deleteSync(recursive: true);
      if (mounted) setState(() => _calibrating = false);
    }
  }

  void _done() {
    widget.sound.change(input: _input, output: _output, calibration: _calibration);
    Navigator.pop(context);
  }

  @override
  Widget build(BuildContext context) {
    final t = context.t;
    return DialogFrame(
      title: t.sound.title,
      width: 560,
      buttons: [
        Button(t.connect.cancel, onPressed: _calibrating ? null : () => Navigator.pop(context)),
        Button(t.bandDialog.ok, primary: true, onPressed: _calibrating ? null : _done),
      ],
      children: [
        _microphone(t),
        if (_input != null) _meter(t),
        _loudspeaker(t),
        if (_input != null) ...[const Divider(height: 1, color: Tokens.border), _calibrationRow(t)],
        if (_input != null && _calibration != null)
          Text('✓ ${t.sound.calibrated(day: day(t, _calibration!.at))}', style: Styles.body),
        if (_noTone) Problem(t.sound.noTone),
        if (_problem case final code?) Problem(deviceProblem(t, code)),
        Notice(t.sound.keep),
      ],
    );
  }

  Widget _microphone(Translations t) {
    final input = _input, there = {for (final d in _devices.inputs) d.id: d};
    final names = {
      '': t.measure.none,
      for (final d in there.values) d.id: d.name,
      if (input != null && !there.containsKey(input.id)) input.id: input.name, // unplugged
    };
    final channels = math.max(there[input?.id]?.channels ?? 1, (input?.channel ?? 0) + 1);
    return Labelled(
      t.measure.earMic,
      Row(
        children: [
          Expanded(
            flex: 2,
            child: Choice<String>(
              options: names,
              value: input?.id ?? '',
              onSelected: _calibrating ? null : (id) => _choose(id == '' ? null : EarInput(id, names[id]!, 0)),
            ),
          ),
          const SizedBox(width: 8),
          Expanded(
            child: Choice<int>(
              options: {for (var c = 0; c < channels; c++) c: t.sound.input(number: c + 1)},
              value: input?.channel ?? 0,
              onSelected: input == null || _calibrating ? null : (c) => _choose(EarInput(input.id, input.name, c)),
            ),
          ),
        ],
      ),
    );
  }

  Widget _meter(Translations t) {
    final db = _power == null || _power! <= 0 ? null : 10 * math.log(_power!) / math.ln10;
    return Column(
      children: [
        LinearProgressIndicator(
          value: db == null ? 0 : ((db + 80) / 80).clamp(0, 1),
          minHeight: 6,
          borderRadius: BorderRadius.circular(3),
          color: Tokens.success,
          backgroundColor: Tokens.border,
        ),
        const SizedBox(height: 4),
        Row(
          children: [
            Expanded(child: Text(t.sound.meter, style: Styles.hint)),
            Text(t.sound.level(db: db == null ? '–' : plain(db, 0)), style: Styles.hint),
          ],
        ),
      ],
    );
  }

  Widget _loudspeaker(Translations t) {
    final output = _output;
    final names = {
      '': t.measure.standardOutput,
      for (final d in _devices.outputs) d.id: d.name,
      if (output != null && _devices.outputs.every((d) => d.id != output.id)) output.id: output.name,
    };
    return Labelled(
      t.measure.speaker,
      Row(
        children: [
          Expanded(
            child: Choice(
              options: names,
              value: output?.id ?? '',
              onSelected: (id) => setState(() {
                _card.silence();
                _playing = false;
                _output = id == '' ? null : (id: id, name: names[id]!);
              }),
            ),
          ),
          const SizedBox(width: 8),
          Button(_playing ? t.run.stop : t.sound.tryOut, onPressed: _calibrating ? null : _tryOut),
        ],
      ),
    );
  }

  Widget _calibrationRow(Translations t) => Row(
    children: [
      Expanded(
        child: Column(
          crossAxisAlignment: CrossAxisAlignment.start,
          children: [
            Text(t.sound.calibrateTitle, style: Styles.button),
            Text(t.sound.calibrateHint, style: Styles.hint),
          ],
        ),
      ),
      const SizedBox(width: 12),
      SizedBox(
        width: 124,
        child: Segments<int>(
          options: const {94: '94 dB', 114: '114 dB'},
          selected: _calibrator,
          onSelected: _calibrating ? null : (db) => setState(() => _calibrator = db),
        ),
      ),
      const SizedBox(width: 8),
      Button(t.sound.calibrate, onPressed: _calibrating || _power == null ? null : _calibrate),
    ],
  );
}
