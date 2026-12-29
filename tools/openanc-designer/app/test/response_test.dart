// SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
// SPDX-License-Identifier: Apache-2.0
import 'package:flutter_test/flutter_test.dart';
import 'package:openanc_designer/src/format.dart';
import 'package:openanc_designer/src/project/response.dart';

/// Flat at [db], but [bass] dB below 300 Hz.
Response path(double bass, {double coherence = 1}) {
  final f = [for (var hz = 20.0; hz < 20000; hz *= 1.1) hz];
  return Response(f, [for (final x in f) x < 300 ? bass : 0.0], [for (final _ in f) 0], [
    for (final x in f) x < 300 ? coherence : 1,
  ]);
}

void main() {
  test('reads a measurement', () {
    final r = Response.parse('# made by a test\nfreq_hz,re,im,coherence\n100,1,0,0.5\n200,0,-10,1\n')!;
    expect(r.frequencies, [100, 200]);
    expect(r.magnitude[0], closeTo(0, 1e-9));
    expect(r.magnitude[1], closeTo(20, 1e-9));
    expect(r.phase[1], closeTo(-90, 1e-9));
    expect(r.coherence, [0.5, 1]);
    expect(Response.parse('100,1,0\n')!.coherence, [1]);
  });

  test('refuses a damaged file', () {
    expect(Response.parse('freq_hz,re,im\n'), isNull);
    expect(Response.parse('100,1,0\n200,1\n'), isNull);
    expect(Response.parse('100,1,0\nabc,1,0\n'), isNull);
    expect(Response.parse('200,1,0\n100,1,0\n'), isNull);
  });

  test('finds the fitting that leaks', () {
    final all = {1: path(0), 2: path(0.5), 3: path(-0.5), 4: path(-8, coherence: 0.78), 5: path(-6)};
    final leak = Leak.find(all, {})!;
    expect((leak.fitting, leak.dropDb.round(), leak.coherence), (4, 8, 0.78));
    expect(Leak.find(all, {4})!.fitting, 5);
    expect(Leak.find(all, {4, 5}), isNull);
    expect(Leak.find({1: path(0), 2: path(-8)}, {}), isNull, reason: 'two cannot tell which one is wrong');
  });

  test('numbers', () {
    expect([plain(48), plain(0.6), plain(-6), plain(100), plain(-0.001)], ['48', '0.6', '−6', '100', '0']);
    expect(frequencyBand((50, 1000)), '50 Hz–1 kHz');
  });
}
