import 'dart:convert';
import 'dart:typed_data';

import 'package:crypto/crypto.dart';
import 'package:flutter/material.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:http/http.dart' as http;
import 'package:http/testing.dart';
import 'package:tap_deck/screens/bluetooth_screen.dart';
import 'package:tap_deck/services/deck_ble.dart';
import 'package:tap_deck/services/deck_client.dart';
import 'package:tap_deck/services/deck_radio.dart';
import 'package:tap_deck/services/firmware_feed.dart';
import 'package:tap_deck/theme/fox_theme.dart';

import 'deck_ble_test.dart' show FakeDeck, image;

class FakeRadio implements DeckRadio {
  FakeRadio(this.deck);

  final FakeDeck deck;

  @override
  bool get hasPicker => false;

  @override
  Future<FoundDeck?> pick() async => null;

  @override
  Stream<List<FoundDeck>> scan() => Stream<List<FoundDeck>>.value(
        <FoundDeck>[const FoundDeck(id: '1', name: 'Tap Deck', signal: -50)],
      );

  @override
  Future<DeckLink> connect(String id) async => deck;
}

FirmwareFeed feedWith(Uint8List file, {String? sum}) => FirmwareFeed(
      client: MockClient((http.Request request) async {
        if (request.url.path.endsWith('manifest.json')) {
          return http.Response(
            jsonEncode(<String, Object?>{
              'version': '0.2.1',
              'boards': <String, Object?>{
                '2.8': <String, Object?>{
                  'app': <String, Object?>{
                    'file': 'tapdeck-2.8-app.bin',
                    'size': file.length,
                    'sha256': sum ?? sha256.convert(file).toString(),
                  },
                },
              },
            }),
            200,
          );
        }
        return http.Response.bytes(file, 200);
      }),
    );

void main() {
  test('versions are compared as numbers', () {
    expect(FirmwareFeed.isNewer('0.2.10', '0.2.9'), isTrue);
    expect(FirmwareFeed.isNewer('0.2.0', '0.2.0'), isFalse);
    expect(FirmwareFeed.isNewer('0.2.0', '0.3.0'), isFalse);
    expect(FirmwareFeed.isNewer('0.2.0', '0.0.0-dev'), isTrue);
  });

  test('a damaged download is refused', () async {
    final FirmwareFeed good = feedWith(image(5000));
    final FirmwareRelease release = await good.latest();
    expect((await good.download(release, '2.8')).length, 5000);
    await expectLater(good.download(release, '3.5-waveshare'), throwsA(isA<DeckException>()));
    final FirmwareFeed bad = feedWith(image(5000), sum: 'ff');
    await expectLater(bad.download(await bad.latest(), '2.8'), throwsA(isA<DeckException>()));
  });

  test('an update over Wi-Fi carries the checksum and the marker header', () async {
    final Uint8List file = image(10000);
    late http.Request seen;
    double done = 0;
    final DeckClient client = DeckClient(
      'tapdeck.local',
      client: MockClient((http.Request request) async {
        seen = request;
        return http.Response('{"ok":true}', 200);
      }),
    );
    await client.update(file, (double d) => done = d);
    expect(seen.url.path, '/api/update');
    expect(seen.bodyBytes, file);
    expect(seen.headers['X-Tap-Deck'], '1');
    expect(seen.headers['X-Sha256'], sha256.convert(file).toString());
    expect(done, 1);
  });

  testWidgets('the Bluetooth screen finds the device and shows Wi-Fi and firmware', (WidgetTester tester) async {
    tester.view.physicalSize = const Size(1200, 4000);
    tester.view.devicePixelRatio = 2;
    addTearDown(tester.view.reset);
    await tester.pumpWidget(MaterialApp(
      theme: buildFoxTheme(),
      home: BluetoothScreen(radio: FakeRadio(FakeDeck()), feed: feedWith(image(5000))),
    ));
    await tester.tap(find.text('FIND TAP DECK'));
    await tester.pumpAndSettle();
    await tester.tap(find.text('Tap Deck'));
    await tester.pumpAndSettle();
    expect(find.text('LINKED'), findsOneWidget);
    expect(find.text('Version 0.2.1 is available.'), findsOneWidget);
    await tester.tap(find.text('LIST NETWORKS'));
    // Cancelling a stream subscription finishes outside the test's fake clock, so give it real time.
    await tester.runAsync(() => Future<void>.delayed(const Duration(milliseconds: 50)));
    await tester.pumpAndSettle();
    expect(find.text('caf\u00E9'), findsOneWidget);
  });
}
