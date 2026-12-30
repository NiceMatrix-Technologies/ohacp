// SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
// SPDX-License-Identifier: Apache-2.0
import '../../i18n/strings.g.dart';
import 'project.dart';

String pathName(Translations t, Path p) => switch (p) {
  Path.secondary => t.measure.secondary,
  Path.primary => t.measure.primary,
  Path.passive => t.measure.passive,
  Path.open => t.measure.open,
};
