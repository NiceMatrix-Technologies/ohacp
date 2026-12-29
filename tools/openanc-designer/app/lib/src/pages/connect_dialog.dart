// SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
// SPDX-License-Identifier: Apache-2.0
import 'package:material_ui/material_ui.dart';

import '../../i18n/strings.g.dart';
import '../device/device.dart';
import '../device/device_texts.dart';
import '../project/project.dart';
import '../widgets/basics.dart';
import '../widgets/dialog_frame.dart';
import '../theme.dart';

/// Connects to the sample; closes by itself when it is there.
class ConnectDialog extends StatefulWidget {
  const ConnectDialog(this.project, this.device, {super.key});

  final Project project;
  final Device device;

  static Future<void> show(BuildContext context, Project project, Device device) =>
      showDialog<void>(context: context, barrierDismissible: false, builder: (_) => ConnectDialog(project, device));

  /// Asks for the connection when there is none; false when there is still none afterwards.
  static Future<bool> ensure(BuildContext context, Project project, Device device) async {
    if (device.state != DeviceState.connected) await show(context, project, device);
    return device.state == DeviceState.connected;
  }

  @override
  State<ConnectDialog> createState() => _ConnectDialogState();
}

class _ConnectDialogState extends State<ConnectDialog> {
  @override
  void initState() {
    super.initState();
    _connect();
  }

  Future<void> _connect() async {
    if (widget.device.failure?.code == 'binding_unknown') widget.project.forgetBinding();
    try {
      await widget.device.connect(widget.project.folder);
      if (mounted) Navigator.pop(context);
    } on DeviceException {
      // Shown from device.failure.
    }
  }

  void _cancel() {
    if (widget.device.state != DeviceState.connected) widget.device.disconnect();
    Navigator.pop(context);
  }

  @override
  Widget build(BuildContext context) => ListenableBuilder(
    listenable: widget.device,
    builder: (context, _) {
      final t = context.t, d = widget.device, failure = d.failure;
      final found = d.model.isNotEmpty;
      final searching = d.state == DeviceState.searching;
      StageMark mark(bool done, bool running) => done
          ? StageMark.done
          : running
          ? (failure == null ? StageMark.running : StageMark.failed)
          : StageMark.waiting;
      final bound = d.state == DeviceState.connected;
      return DialogFrame(
        title: t.connect.title,
        buttons: [
          Button(t.connect.cancel, onPressed: _cancel),
          if (failure != null) Button(t.connect.retry, primary: true, onPressed: _connect),
        ],
        children: [
          Text(
            d.simulated ? t.connect.hintSimulated : t.connect.hint,
            style: Styles.body.copyWith(color: Tokens.textSecondary),
          ),
          StageLine(
            mark(found, true),
            t.connect.find,
            hint: found ? t.connect.found(model: d.model, version: d.firmware) : null,
          ),
          StageLine(
            mark(bound, found),
            t.connect.bind,
            hint: d.state == DeviceState.binding ? t.connect.bindHint : null,
          ),
          StageLine(mark(bound, found && !searching && d.state != DeviceState.binding), t.connect.check),
          if (failure != null) Problem(deviceProblem(t, failure.code), detail: failure.detail),
        ],
      );
    },
  );
}
