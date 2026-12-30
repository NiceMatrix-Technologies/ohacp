// SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
// SPDX-License-Identifier: Apache-2.0
import '../../i18n/strings.g.dart';

/// The app's words for the codes of DeviceException and of the runs.
String deviceProblem(Translations t, String code) => switch (code) {
  'not_found' => t.deviceError.notFound,
  'no_bluetooth' || 'bluetooth' => t.deviceError.noBluetooth,
  'no_debug_firmware' => t.deviceError.noDebugFirmware,
  'no_storage' => t.deviceError.noStorage,
  'not_bound' => t.deviceError.notBound,
  'binding_unknown' => t.deviceError.bindingUnknown,
  'other_earphone' => t.deviceError.otherEarphone,
  'lost' => t.deviceError.lost,
  'busy' => t.deviceError.busy,
  'storage_full' => t.deviceError.storageFull,
  'interrupted' || 'no_end' => t.deviceError.interrupted,
  'gaps' => t.deviceError.gaps,
  'overload' => t.deviceError.overload,
  'limits' => t.deviceError.limits,
  'wrong_key' => t.deviceError.wrongKey,
  'no_block' => t.deviceError.noBlock,
  'protection' => t.deviceError.unstable,
  'noise_weak' => t.deviceError.noiseWeak,
  'path' => t.deviceError.path,
  'sound_lost' => t.deviceError.soundLost,
  'ear_denied' => t.deviceError.earDenied,
  'ear_silent' => t.deviceError.earSilent,
  'ear_overload' => t.deviceError.earOverload,
  'ear_weak' => t.deviceError.earWeak,
  'cancelled' => t.deviceError.cancelled,
  _ => t.deviceError.other,
};
