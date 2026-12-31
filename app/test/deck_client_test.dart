import 'package:flutter_test/flutter_test.dart';
import 'package:http/http.dart' as http;
import 'package:http/testing.dart';
import 'package:tap_deck/services/deck_client.dart';

void main() {
  test('addresses are cleaned', () {
    expect(DeckClient.cleanHost(' http://tapdeck.local/ '), 'tapdeck.local');
    expect(DeckClient.cleanHost('192.168.1.57'), '192.168.1.57');
  });

  test('status is read and errors carry the device message', () async {
    final MockClient mock = MockClient((http.Request request) async {
      if (request.url.path == '/api/status') {
        return http.Response(
          '{"version":"0.1.0","ip":"192.168.1.57","wifi":{"ap":false,"ssid":"home","rssi":-50},"reader":true,"speakers":true,'
          '"room":{"uuid":"RINCON_1","name":"Living Room"},"state":"playing",'
          '"track":{"title":"Glass Harbor","artist":"Low Tide Motel","album":"Paper Rivers","position":3,"duration":221},'
          '"card":{"present":true,"uid":"04 A2","link":"x"},"write":{"state":"idle","message":"","link":""}}',
          200,
        );
      }
      expect(request.method, 'POST');
      expect(request.bodyFields['url'], 'nope');
      return http.Response('{"error":"That is not a link the speakers can play."}', 400);
    });
    final DeckClient client = DeckClient('tapdeck.local', client: mock);
    final DeckStatus status = await client.status();
    expect(status.roomName, 'Living Room');
    expect(status.playState, 'playing');
    expect(status.title, 'Glass Harbor');
    expect(status.cardPresent, isTrue);
    expect(
      () => client.armWrite('nope'),
      throwsA(isA<DeckException>().having((DeckException e) => e.message, 'message', contains('not a link'))),
    );
  });

  test('shuffle, the volume and what the screen shows', () async {
    final List<String> sent = <String>[];
    String extra = '';
    final DeckClient client = DeckClient('tapdeck.local', client: MockClient((http.Request request) async {
      if (request.method == 'POST') {
        sent.add('${request.url.path} ${request.bodyFields}');
        return http.Response('{"ok":true}', 200);
      }
      return http.Response('{"version":"0.1.0"$extra}', 200);
    }));

    DeckStatus status = await client.status(); // firmware that has none of them
    expect(status.shuffle, isNull);
    expect(status.volume, isNull);
    expect(status.gameInFront, isNull);

    extra = ',"shuffle":true,"volume":34,"game":{"running":true,"title":"Paper Pilot","system":"SNES","front":true}';
    status = await client.status();
    expect(status.shuffle, isTrue);
    expect(status.volume, 34);
    expect(status.gameInFront, isTrue);

    await client.setShuffle(on: false);
    await client.setVolume(40);
    await client.showOnScreen(game: false);
    expect(sent, <String>['/api/shuffle {state: off}', '/api/volume {level: 40}', '/api/show {what: music}']);
  });
}
