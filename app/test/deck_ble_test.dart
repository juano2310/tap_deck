import 'dart:async';
import 'dart:convert';
import 'dart:typed_data';

import 'package:crypto/crypto.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:tap_deck/services/deck_ble.dart';
import 'package:tap_deck/services/deck_client.dart';

/// Plays the device's side of firmware/tapdeck/ble.cpp.
class FakeDeck implements DeckLink {
  FakeDeck({this.max = 512, this.loseAfter});

  final int max;

  /// Pretends a piece went missing after this many bytes.
  final int? loseAfter;

  final StreamController<Uint8List> _events = StreamController<Uint8List>.broadcast();
  final Completer<void> _closed = Completer<void>();
  final BytesBuilder received = BytesBuilder();
  final List<String> commands = <String>[];
  String joined = '';
  int size = 0;
  List<int> sum = <int>[];
  int acked = 0;
  int mostWaiting = 0;
  final List<bool> hurried = <bool>[];

  @override
  Future<void> hurry(bool on) async => hurried.add(on);

  void send(Map<String, Object?> json) => _events.add(Uint8List.fromList(utf8.encode(jsonEncode(json))));

  @override
  Stream<Uint8List> get events => _events.stream;

  @override
  Future<void> get closed => _closed.future;

  void drop() => _closed.complete();

  @override
  Future<void> close() async {}

  @override
  Future<Uint8List> read(String characteristic) async {
    expect(characteristic, DeckUuids.status);
    return Uint8List.fromList(utf8.encode(
        '{"board":"3.5-waveshare","version":"0.2.0","ap":false,"up":true,"ssid":"home","ip":"192.168.1.57","reader":true,"speakers":true,"room":"Kitchen"}'));
  }

  @override
  Future<void> write(String characteristic, Uint8List value, {required bool reply}) async {
    if (characteristic == DeckUuids.data) {
      expect(reply, isFalse);
      expect(value.length, lessThanOrEqualTo(max));
      expect(ByteData.sublistView(value).getUint32(0, Endian.little), received.length);
      received.add(value.sublist(4));
      mostWaiting = received.length - acked > mostWaiting ? received.length - acked : mostWaiting;
      final int? limit = loseAfter;
      if (limit != null && received.length > limit) {
        send(<String, Object?>{'t': 'err', 'of': 'U', 'msg': 'Part of the update was lost on the way.'});
      } else if (received.length - acked >= 2048) {
        final int n = received.length;
        Timer.run(() {
          acked = n;
          send(<String, Object?>{'t': 'ack', 'n': n});
        });
      }
      return;
    }
    expect(characteristic, DeckUuids.command);
    final String name = String.fromCharCode(value[0]);
    commands.add(name);
    switch (name) {
      case 'N':
        send(<String, Object?>{'t': 'net', 'ssid': 'home', 'rssi': -48, 'lock': true});
        send(<String, Object?>{'t': 'net', 'ssid': 'caf\u00E9', 'rssi': -70, 'lock': false});
        send(<String, Object?>{'t': 'nets'});
      case 'W':
        final int zero = value.indexOf(0);
        joined = '${utf8.decode(value.sublist(1, zero))}/${utf8.decode(value.sublist(zero + 1))}';
        send(<String, Object?>{'t': 'ok', 'of': 'W'});
      case 'U':
        size = ByteData.sublistView(value).getUint32(1, Endian.little);
        sum = value.sublist(5);
        send(<String, Object?>{'t': 'ok', 'of': 'U', 'max': max});
      case 'E':
        final bool ok = received.length == size && sha256.convert(received.toBytes()).bytes.join() == sum.join();
        send(ok
            ? <String, Object?>{'t': 'ok', 'of': 'E'}
            : <String, Object?>{'t': 'err', 'of': 'E', 'msg': 'The update was damaged on the way.'});
    }
  }
}

Uint8List image(int size) => Uint8List.fromList(List<int>.generate(size, (int i) => (i * 7 + i ~/ 251) & 0xFF));

void main() {
  test('status and networks are read', () async {
    final DeckBle deck = DeckBle(FakeDeck());
    final DeckBleStatus status = await deck.status();
    expect(status.board, '3.5-waveshare');
    expect(status.online, isTrue);
    final FakeDeck fake = deck.link as FakeDeck;
    final List<WifiNetwork> networks = await deck.networks();
    expect(fake.hurried, isEmpty); // only an update asks for the quick connection
    expect(networks.map((WifiNetwork n) => n.name), <String>['home', 'caf\u00E9']);
    expect(networks.last.locked, isFalse);
  });

  test('a network is sent with its password', () async {
    final FakeDeck fake = FakeDeck();
    final DeckBle deck = DeckBle(fake);
    await deck.joinWifi('caf\u00E9', 'long enough');
    expect(fake.joined, 'caf\u00E9/long enough');
    await expectLater(deck.joinWifi('home', 'short'), throwsA(isA<DeckException>()));
  });

  test('an update arrives whole and never runs ahead of the device', () async {
    for (final int max in <int>[20, 182, 512]) {
      final FakeDeck fake = FakeDeck(max: max);
      final Uint8List sent = image(50001);
      double done = 0;
      await DeckBle(fake).update(sent, (double d) => done = d);
      expect(fake.received.toBytes(), sent);
      expect(fake.mostWaiting, lessThanOrEqualTo(DeckBle.window));
      expect(fake.commands, <String>['X', 'U', 'E']);
      expect(fake.hurried, <bool>[true, false]);
      expect(done, 1);
    }
  });

  test('an update stops with the reason the device gives', () async {
    final FakeDeck fake = FakeDeck(loseAfter: 9000);
    await expectLater(
      DeckBle(fake).update(image(50000), (double d) {}),
      throwsA(isA<DeckException>().having((DeckException e) => e.message, 'message', contains('lost on the way'))),
    );
    expect(fake.commands.last, 'X');
    expect(fake.commands, isNot(contains('E')));
  });

  test('a lost connection ends a wait', () async {
    final FakeDeck fake = FakeDeck();
    final DeckBle deck = DeckBle(fake);
    fake.drop();
    await Future<void>.delayed(Duration.zero);
    await expectLater(deck.networks(), throwsA(isA<DeckException>()));
  });
}
