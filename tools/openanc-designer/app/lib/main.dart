// SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
// SPDX-License-Identifier: Apache-2.0
import 'dart:io';

import 'package:material_ui/material_ui.dart';

import 'i18n/strings.g.dart';
import 'src/app.dart';
import 'src/pages/start_page.dart';
import 'src/project/recents.dart';

/// A project folder can be given as the first argument, or in OAD_PROJECT, to open it at once.
void main(List<String> arguments) {
  WidgetsFlutterBinding.ensureInitialized();
  LocaleSettings.useDeviceLocaleSync();
  final folder = arguments.firstOrNull ?? Platform.environment['OAD_PROJECT'];
  runApp(
    DesignerApp(
      home: StartPage(recents: Recents.ofUser(), open: folder),
    ),
  );
}
