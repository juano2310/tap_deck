import 'dart:convert';
import 'dart:typed_data';

import 'package:crypto/crypto.dart';
import 'package:flutter/material.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:http/http.dart' as http;
import 'package:http/testing.dart';
import 'package:tap_deck/app.dart';
import 'package:tap_deck/app_controller.dart';
import 'package:tap_deck/screens/bluetooth_screen.dart';
import 'package:tap_deck/services/deck_ble.dart';
import 'package:tap_deck/services/deck_client.dart';
import 'package:tap_deck/services/deck_radio.dart';
import 'package:tap_deck/services/firmware_feed.dart';
import 'package:tap_deck/services/firmware_image.dart';
import 'package:tap_deck/theme/fox_theme.dart';
import 'package:tap_deck/widgets/firmware_section.dart';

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
                '3.5-waveshare': <String, Object?>{
                  'app': <String, Object?>{
                    'file': 'tapdeck-3.5-waveshare-app.bin',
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

/// A file with the marks a real one has; [usb] puts the start of the USB file before it.
Uint8List firmware({String board = '3.5-waveshare', String version = '0.2.5', bool usb = false}) {
  final BytesBuilder file = BytesBuilder();
  if (usb) {
    file.add(Uint8List(0x1000)..[0] = 0xE9);
  }
  final Uint8List head = Uint8List(64)..[0] = 0xE9;
  ByteData.sublistView(head).setUint32(32, 0xABCD5432, Endian.little);
  file
    ..add(head)
    ..add(latin1.encode('\u0000TAPDECK-BOARD=$board;\u0000\nTap Deck $version\n\u0000'))
    ..add(image(2000));
  return file.toBytes();
}

Matcher refuses(String reason) =>
    throwsA(isA<DeckException>().having((DeckException e) => e.message, 'message', contains(reason)));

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
    expect((await good.download(release, '3.5-waveshare')).length, 5000);
    await expectLater(good.download(release, '9.9-other'), throwsA(isA<DeckException>()));
    final FirmwareFeed bad = feedWith(image(5000), sum: 'ff');
    await expectLater(bad.download(await bad.latest(), '3.5-waveshare'), throwsA(isA<DeckException>()));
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

  test('a firmware file says what it is', () {
    final FirmwareImage good = FirmwareImage.parse(firmware(board: '9.9-other', version: '0.0.0-dev'));
    expect(good.board, '9.9-other');
    expect(good.version, '0.0.0-dev');
    expect(() => FirmwareImage.parse(firmware(usb: true)), refuses('-app.bin'));
    expect(() => FirmwareImage.parse(image(5000)), refuses('not a Tap Deck firmware'));
    expect(() => FirmwareImage.parse(Uint8List(0)), refuses('not a Tap Deck firmware'));
  });

  testWidgets('a file is installed after a question, and only when it fits', (WidgetTester tester) async {
    Uint8List? chosen;
    final List<Uint8List> sent = <Uint8List>[];
    final List<bool> busy = <bool>[];
    await tester.pumpWidget(MaterialApp(
      theme: buildFoxTheme(),
      home: Scaffold(
        body: ListView(children: <Widget>[
          FirmwareSection(
            board: '3.5-waveshare',
            version: '0.2.1',
            feed: feedWith(image(5000)),
            pick: () async => chosen,
            install: (Uint8List file, void Function(double done) onProgress) async => sent.add(file),
            onBusy: busy.add,
            onInstalled: () {},
          ),
        ]),
      ),
    ));
    await tester.pumpAndSettle();
    expect(find.text('This is the latest version.'), findsOneWidget);

    // None chosen, one for another board, and one that is not wanted after all.
    await tester.tap(find.text('FROM A FILE'));
    await tester.pumpAndSettle();
    chosen = firmware(board: '9.9-other');
    await tester.tap(find.text('FROM A FILE'));
    await tester.pumpAndSettle();
    expect(find.textContaining('for the 9.9-other board'), findsOneWidget);
    chosen = firmware();
    await tester.tap(find.text('FROM A FILE'));
    await tester.pumpAndSettle();
    expect(find.textContaining('It is version 0.2.5.'), findsOneWidget);
    await tester.tap(find.text('CANCEL'));
    await tester.pumpAndSettle();
    expect(sent, isEmpty);
    expect(busy.last, isFalse);

    await tester.tap(find.text('FROM A FILE'));
    await tester.pumpAndSettle();
    await tester.tap(find.text('INSTALL'));
    await tester.pumpAndSettle();
    expect(sent.single, chosen);
    expect(busy.last, isFalse);
    expect(find.textContaining('Updated.'), findsOneWidget);
  });

  testWidgets('the first screen offers new firmware and one tap installs it', (WidgetTester tester) async {
    String version = '0.0.0-dev';
    int updates = 0;
    final Uint8List file = image(5000);
    final AppController controller = AppController(
      feed: feedWith(file),
      open: (String address) => DeckClient(address, client: MockClient((http.Request request) async {
        if (request.url.path == '/api/rooms') {
          return http.Response('[]', 200);
        }
        if (request.url.path == '/api/update') {
          updates++;
          expect(request.bodyBytes, file);
          version = '0.2.1';
          return http.Response('{"ok":true}', 200);
        }
        return http.Response(
          '{"version":"$version","board":"3.5-waveshare","ip":"192.168.1.57","room":{"name":"Kitchen"}}',
          200,
        );
      })),
    );
    tester.view.physicalSize = const Size(400, 1600);
    tester.view.devicePixelRatio = 1;
    addTearDown(tester.view.reset);
    await controller.refreshDeck();
    await tester.pumpWidget(TapDeckApp(controller: controller));
    await tester.pumpAndSettle();
    expect(find.text('New firmware'), findsNothing); // a build from source is not reminded

    version = '0.2.0';
    await controller.refreshDeck();
    await tester.pumpAndSettle();
    expect(find.text('New firmware'), findsOneWidget);
    expect(find.text('VERSION 0.2.1'), findsOneWidget);

    await tester.tap(find.text('UPDATE'));
    await tester.pumpAndSettle();
    expect(updates, 1);
    expect(find.text('This is the latest version.'), findsOneWidget);
    expect(controller.newFirmware, isNull);
  });
}
