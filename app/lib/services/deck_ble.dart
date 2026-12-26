import 'dart:async';
import 'dart:convert';
import 'dart:math' as math;
import 'dart:typed_data';

import 'package:crypto/crypto.dart';

import 'deck_client.dart';

/// Bluetooth identifiers of the device's service (firmware/tapdeck/ble.cpp).
abstract final class DeckUuids {
  static const String service = '7a9d0001-5d1c-4c8e-9b7a-2f6e54415044';
  static const String info = '7a9d0002-5d1c-4c8e-9b7a-2f6e54415044';
  static const String status = '7a9d0003-5d1c-4c8e-9b7a-2f6e54415044';
  static const String command = '7a9d0004-5d1c-4c8e-9b7a-2f6e54415044';
  static const String data = '7a9d0005-5d1c-4c8e-9b7a-2f6e54415044';
  static const String event = '7a9d0006-5d1c-4c8e-9b7a-2f6e54415044';
}

/// An open, paired connection. deck_radio.dart has the real one, tests bring their own.
abstract class DeckLink {
  Future<Uint8List> read(String characteristic);

  /// [reply] waits until the device has confirmed the write.
  Future<void> write(String characteristic, Uint8List value, {required bool reply});

  /// What the device sends on the event characteristic.
  Stream<Uint8List> get events;

  /// Completes when the connection is gone.
  Future<void> get closed;

  /// Asks for a quicker connection while a lot is sent, and for the usual one afterwards. The
  /// device has one radio for Bluetooth and Wi-Fi, so a quick connection the whole time costs it
  /// its network. Does nothing where the system does not let an app ask.
  Future<void> hurry(bool on);

  Future<void> close();
}

class WifiNetwork {
  const WifiNetwork({required this.name, required this.signal, required this.locked});

  final String name;
  final int signal;
  final bool locked;
}

/// What the device says about itself over Bluetooth.
class DeckBleStatus {
  const DeckBleStatus({
    required this.board,
    required this.version,
    required this.setupMode,
    required this.online,
    required this.network,
    required this.ip,
  });

  final String board;
  final String version;
  final bool setupMode;
  final bool online;
  final String network;
  final String ip;

  static DeckBleStatus fromJson(Map<String, Object?> j) => DeckBleStatus(
        board: (j['board'] as String?) ?? '',
        version: (j['version'] as String?) ?? '',
        setupMode: (j['ap'] as bool?) ?? false,
        online: (j['up'] as bool?) ?? false,
        network: (j['ssid'] as String?) ?? '',
        ip: (j['ip'] as String?) ?? '',
      );
}

/// Talks to the device over an open Bluetooth connection: status, Wi-Fi and firmware.
class DeckBle {
  DeckBle(this.link, {this.patience = const Duration(seconds: 12)}) {
    _incoming = link.events.listen(_received);
    unawaited(link.closed.then((_) {
      _gone = true;
      if (!_events.isClosed) {
        _events.addError(const DeckException(_lost));
      }
    }));
  }

  static const String _lost = 'The Bluetooth connection was lost.';

  /// Bytes that may be on the way before the device has confirmed them (WINDOW in ble.cpp).
  static const int window = 8192;

  final DeckLink link;

  /// How long to wait for an answer.
  final Duration patience;

  final StreamController<Map<String, Object?>> _events = StreamController<Map<String, Object?>>.broadcast();
  late final StreamSubscription<Uint8List> _incoming;
  bool _gone = false;

  void _received(Uint8List value) {
    if (_events.isClosed) {
      return;
    }
    try {
      final Object? json = jsonDecode(utf8.decode(value, allowMalformed: true));
      if (json is Map<String, Object?>) {
        _events.add(json);
      }
    } on FormatException catch (_) {
      // A message cut short by a small packet size. The caller's wait runs out or the next one answers.
    }
  }

  Future<DeckBleStatus> status() async {
    final Object? json;
    try {
      json = jsonDecode(utf8.decode(await link.read(DeckUuids.status), allowMalformed: true));
    } catch (_) {
      throw const DeckException('The Tap Deck did not answer over Bluetooth.');
    }
    if (json is! Map<String, Object?>) {
      throw const DeckException('The Tap Deck did not answer over Bluetooth.');
    }
    return DeckBleStatus.fromJson(json);
  }

  Future<void> _send(String characteristic, List<int> value, {bool reply = true}) async {
    if (_gone) {
      throw const DeckException(_lost);
    }
    try {
      await link.write(characteristic, value is Uint8List ? value : Uint8List.fromList(value), reply: reply);
    } catch (_) {
      throw DeckException(_gone ? _lost : 'The Tap Deck did not take the message. Try again.');
    }
  }

  /// Sends a command and waits for its "ok"; an "err" becomes a [DeckException].
  Future<Map<String, Object?>> _ask(String name, List<int> rest, {Duration? limit}) async {
    final Completer<Map<String, Object?>> answer = Completer<Map<String, Object?>>();
    final StreamSubscription<Map<String, Object?>> sub = _events.stream.listen(
      (Map<String, Object?> e) {
        if (answer.isCompleted) {
          return;
        }
        if (e['t'] == 'err') {
          answer.completeError(DeckException((e['msg'] as String?) ?? 'The device refused it.'));
        } else if (e['t'] == 'ok' && e['of'] == name) {
          answer.complete(e);
        }
      },
      onError: (Object error) {
        if (!answer.isCompleted) {
          answer.completeError(error);
        }
      },
    );
    // The answer may fail while the write is still under way; it is awaited below.
    answer.future.ignore();
    try {
      await _send(DeckUuids.command, <int>[name.codeUnitAt(0), ...rest]);
      return await answer.future.timeout(
        limit ?? patience,
        onTimeout: () => throw const DeckException('The Tap Deck did not answer over Bluetooth.'),
      );
    } finally {
      await sub.cancel();
    }
  }

  /// The networks the device can reach, strongest first.
  Future<List<WifiNetwork>> networks() async {
    final List<WifiNetwork> found = <WifiNetwork>[];
    final Completer<void> done = Completer<void>();
    final StreamSubscription<Map<String, Object?>> sub = _events.stream.listen(
      (Map<String, Object?> e) {
        if (e['t'] == 'net') {
          found.add(WifiNetwork(
            name: (e['ssid'] as String?) ?? '',
            signal: (e['rssi'] as num?)?.toInt() ?? 0,
            locked: (e['lock'] as bool?) ?? true,
          ));
        } else if (done.isCompleted) {
          return;
        } else if (e['t'] == 'nets') {
          done.complete();
        } else if (e['t'] == 'err') {
          done.completeError(DeckException((e['msg'] as String?) ?? 'The device refused it.'));
        }
      },
      onError: (Object error) {
        if (!done.isCompleted) {
          done.completeError(error);
        }
      },
    );
    done.future.ignore();
    try {
      await _send(DeckUuids.command, <int>['N'.codeUnitAt(0)]);
      await done.future.timeout(
        patience * 2,
        onTimeout: () => throw const DeckException('The network list did not arrive. Try again.'),
      );
    } finally {
      await sub.cancel();
    }
    return found;
  }

  /// Stores the network. The device answers, then restarts and joins it.
  Future<void> joinWifi(String name, String password) async {
    final List<int> ssid = utf8.encode(name);
    final List<int> pass = utf8.encode(password);
    if (ssid.isEmpty || ssid.length > 32) {
      throw const DeckException('The network name is missing or too long.');
    }
    if (pass.isNotEmpty && (pass.length < 8 || pass.length > 64)) {
      throw const DeckException('A Wi-Fi password has 8 to 64 characters.');
    }
    await _ask('W', <int>[...ssid, 0, ...pass]);
  }

  /// Installs [image]. The device checks it, answers, and restarts with it.
  Future<void> update(Uint8List image, void Function(double done) onProgress) async {
    final ByteData size = ByteData(4)..setUint32(0, image.length, Endian.little);
    int acknowledged = 0;
    Object? failure;
    Completer<void> news = Completer<void>();
    void wake() {
      if (!news.isCompleted) {
        news.complete();
      }
    }

    final StreamSubscription<Map<String, Object?>> sub = _events.stream.listen(
      (Map<String, Object?> e) {
        if (e['t'] == 'ack') {
          acknowledged = math.max(acknowledged, (e['n'] as num?)?.toInt() ?? 0);
          onProgress(acknowledged / image.length);
          wake();
        } else if (e['t'] == 'err') {
          failure = DeckException((e['msg'] as String?) ?? 'The update failed.');
          wake();
        }
      },
      onError: (Object error) {
        failure = error;
        wake();
      },
    );
    try {
      await link.hurry(true);
      await _send(DeckUuids.command, <int>['X'.codeUnitAt(0)]); // drop what an interrupted update left behind
      final Map<String, Object?> ready = await _ask(
        'U',
        <int>[...size.buffer.asUint8List(), ...sha256.convert(image).bytes],
      );
      final int longest = ((ready['max'] as num?)?.toInt() ?? 20).clamp(20, 512);
      final int piece = longest - 4;

      int sent = 0;
      while (sent < image.length) {
        final int n = math.min(piece, image.length - sent);
        while (failure == null && sent + n - acknowledged > window) {
          news = Completer<void>();
          await news.future.timeout(
            patience,
            onTimeout: () => throw const DeckException('The Tap Deck stopped answering. Try again.'),
          );
        }
        final Object? problem = failure;
        if (problem != null) {
          throw problem;
        }
        final Uint8List packet = Uint8List(4 + n);
        ByteData.sublistView(packet).setUint32(0, sent, Endian.little);
        packet.setRange(4, 4 + n, image, sent);
        await _send(DeckUuids.data, packet, reply: false);
        sent += n;
      }
      await _ask('E', <int>[], limit: patience * 4);
      onProgress(1);
    } catch (_) {
      if (!_gone) {
        try {
          await _send(DeckUuids.command, <int>['X'.codeUnitAt(0)]);
        } on DeckException catch (_) {
          // The device gives up by itself after a while.
        }
      }
      rethrow;
    } finally {
      await sub.cancel();
      if (!_gone) {
        await link.hurry(false);
      }
    }
  }

  Future<void> close() async {
    _gone = true;
    await _incoming.cancel();
    await _events.close();
    await link.close();
  }
}
