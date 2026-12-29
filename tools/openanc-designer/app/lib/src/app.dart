// SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
// SPDX-License-Identifier: Apache-2.0
import 'package:material_ui/material_ui.dart';

import '../i18n/strings.g.dart';
import 'theme.dart';

/// Theme and language around a page.
class DesignerApp extends StatelessWidget {
  const DesignerApp({super.key, required this.home});

  final Widget home;

  @override
  Widget build(BuildContext context) => TranslationProvider(
    child: Builder(
      builder: (context) => MaterialApp(
        title: context.t.app.title,
        debugShowCheckedModeBanner: false,
        theme: designerTheme(),
        locale: TranslationProvider.of(context).flutterLocale,
        supportedLocales: AppLocaleUtils.supportedLocales,
        localizationsDelegates: GlobalMaterialLocalizations.delegates,
        home: home,
      ),
    ),
  );
}
