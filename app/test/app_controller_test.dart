import 'package:flutter_test/flutter_test.dart';
import 'package:http/http.dart' as http;
import 'package:http/testing.dart';
import 'package:tap_deck/app_controller.dart';
import 'package:tap_deck/services/deck_client.dart';

void main() {
  test('the device is asked by number once it has given one, and by name again when that stops', () async {
    final List<String> asked = <String>[];
    String ip = '192.168.1.57';
    bool numberAnswers = true;
    final MockClient mock = MockClient((http.Request request) async {
      asked.add(request.url.host);
      if (request.url.host != 'tapdeck.local' && !numberAnswers) {
        throw http.ClientException('unreachable');
      }
      return http.Response('{"version":"0.2.0","ip":"$ip","wifi":{"ap":false,"ssid":"home"}}', 200);
    });
    final AppController controller = AppController(open: (String address) => DeckClient(address, client: mock));

    await controller.refreshDeck();
    await controller.refreshDeck();
    expect(asked, <String>['tapdeck.local', '192.168.1.57']);
    expect(controller.client.host, '192.168.1.57');
    expect(identical(controller.client, controller.client), isTrue);

    // The router gave it a new number.
    asked.clear();
    numberAnswers = false;
    ip = '192.168.1.80';
    await controller.refreshDeck();
    expect(asked, <String>['192.168.1.57', 'tapdeck.local']);
    expect(controller.deck, isNotNull);
    expect(controller.client.host, '192.168.1.80');
  });

  test('an address that is not a .local name is used as it is', () async {
    final List<String> asked = <String>[];
    final MockClient mock = MockClient((http.Request request) async {
      asked.add(request.url.host);
      return http.Response('{"version":"0.2.0","ip":"192.168.1.57","wifi":{"ap":false,"ssid":"home"}}', 200);
    });
    final AppController controller = AppController(open: (String address) => DeckClient(address, client: mock));
    controller.host = 'deck.example.com';
    await controller.refreshDeck();
    await controller.refreshDeck();
    expect(asked, <String>['deck.example.com', 'deck.example.com']);
  });
}
