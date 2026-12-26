import 'dart:async';

import 'package:flutter/foundation.dart';
import 'package:universal_ble/universal_ble.dart';

import 'deck_ble.dart';
import 'deck_client.dart';

class FoundDeck {
  const FoundDeck({required this.id, required this.name, this.signal});

  final String id;
  final String name;
  final int? signal;
}

/// Finds Tap Decks over Bluetooth and connects to them. Tests bring their own.
abstract class DeckRadio {
  /// True when the system shows its own list to pick from (browsers), so [pick] is used
  /// in place of [scan].
  bool get hasPicker;

  /// The device the user picked, null when they closed the list.
  Future<FoundDeck?> pick();

  /// All devices found so far, each time one is added. Ends by itself.
  Stream<List<FoundDeck>> scan();

  /// Connects and pairs. The system asks for the code on the device's screen the first time.
  Future<DeckLink> connect(String id);
}

class UniversalDeckRadio implements DeckRadio {
  const UniversalDeckRadio();

  static const Duration _scanTime = Duration(seconds: 12);
  static const Duration _pairTime = Duration(seconds: 90);
  static const Duration _pause = Duration(seconds: 1);

  static const String _unreachable =
      'Could not reach the Tap Deck. Make sure it is on and nearby, and that no other phone or computer is connected to it.';

  @override
  bool get hasPicker => kIsWeb;

  static Future<void> _ready() async {
    try {
      await UniversalBle.requestPermissions();
    } catch (_) {
      throw const DeckException('Tap Deck needs the Bluetooth permission. Allow it in the phone\u2019s settings, then try again.');
    }
    AvailabilityState state;
    try {
      state = await UniversalBle.getBluetoothAvailabilityState();
    } catch (_) {
      return; // not every system can say
    }
    switch (state) {
      case AvailabilityState.poweredOff:
        throw const DeckException('Bluetooth is off. Turn it on and try again.');
      case AvailabilityState.unauthorized:
        throw const DeckException('Tap Deck needs the Bluetooth permission. Allow it in the settings, then try again.');
      case AvailabilityState.unsupported:
        throw const DeckException(
          kIsWeb
              ? 'This browser has no Bluetooth. Use Chrome or Edge on a computer or Android, or the Tap Deck app on a phone.'
              : 'This device has no Bluetooth LE.',
        );
      default:
        return;
    }
  }

  static ScanFilter get _filter => ScanFilter(withServices: <String>[DeckUuids.service]);

  static String _name(BleDevice device) {
    final String? name = device.name;
    return name == null || name.isEmpty ? 'Tap Deck' : name;
  }

  @override
  Future<FoundDeck?> pick() async {
    await _ready();
    try {
      final BleDevice device = await UniversalBle.requestDevice(scanFilter: _filter);
      return FoundDeck(id: device.deviceId, name: _name(device));
    } on WebBluetoothGloballyDisabled catch (_) {
      throw const DeckException('Bluetooth is switched off in this browser. Try Chrome or Edge.');
    } catch (_) {
      return null; // closed without a choice
    }
  }

  @override
  Stream<List<FoundDeck>> scan() {
    final Map<String, FoundDeck> found = <String, FoundDeck>{};
    StreamSubscription<BleDevice>? results;
    Timer? end;
    bool scanning = false;
    bool stopped = false;
    late final StreamController<List<FoundDeck>> out;

    Future<void> stop() async {
      stopped = true;
      end?.cancel();
      await results?.cancel();
      if (scanning) {
        scanning = false;
        try {
          await UniversalBle.stopScan();
        } catch (_) {}
      }
    }

    Future<void> start() async {
      try {
        await _ready();
        if (stopped) {
          return;
        }
        results = UniversalBle.scanStream.listen((BleDevice device) {
          // The name comes in a second packet, so a later sighting may know more.
          final FoundDeck? known = found[device.deviceId];
          final String name = _name(device);
          found[device.deviceId] = FoundDeck(
            id: device.deviceId,
            name: name == 'Tap Deck' && known != null ? known.name : name,
            signal: device.rssi ?? known?.signal,
          );
          if (!out.isClosed) {
            out.add(found.values.toList());
          }
        });
        scanning = true;
        await UniversalBle.startScan(scanFilter: _filter);
        if (stopped) {
          try {
            await UniversalBle.stopScan();
          } catch (_) {}
          return;
        }
        end = Timer(_scanTime, () async {
          await stop();
          await out.close();
        });
      } catch (e) {
        await stop();
        if (!out.isClosed) {
          out.addError(e is DeckException ? e : const DeckException('Could not look for the Tap Deck.'));
          await out.close();
        }
      }
    }

    out = StreamController<List<FoundDeck>>(onListen: () => unawaited(start()), onCancel: stop);
    return out.stream;
  }

  static Future<void> _quietly(Future<void> Function() action) async {
    try {
      await action();
    } catch (_) {}
  }

  static Future<void> _drop(String id) async {
    await _quietly(() => UniversalBle.disconnect(id));
    await Future<void>.delayed(_pause);
  }

  /// Connects and checks that this is a Tap Deck. The first try often fails for no reason.
  static Future<void> _reach(String id) async {
    for (int attempt = 0; attempt < 3; attempt++) {
      List<BleService> services;
      try {
        await UniversalBle.connect(id, timeout: const Duration(seconds: 15));
        services = await UniversalBle.discoverServices(id);
      } catch (_) {
        await _drop(id);
        continue;
      }
      if (!services.any((BleService s) => s.uuid.toLowerCase() == DeckUuids.service)) {
        await _drop(id);
        throw const DeckException('This device is not a Tap Deck, or its firmware is too old for Bluetooth.');
      }
      return;
    }
    throw const DeckException(_unreachable);
  }

  /// Reads something only a paired phone may read; that is also what makes some systems pair.
  static Future<bool> _isTrusted(String id) async {
    for (int attempt = 0; attempt < 3; attempt++) {
      try {
        await UniversalBle.read(id, DeckUuids.service, DeckUuids.status, timeout: attempt == 0 ? _pairTime : const Duration(seconds: 15));
        return true;
      } catch (_) {
        await Future<void>.delayed(_pause);
      }
    }
    return false;
  }

  static Future<void> _pair(String id) async {
    if (!BleCapabilities.hasSystemPairingApi) {
      return; // iOS and browsers pair by themselves on the first protected read
    }
    try {
      await UniversalBle.pair(id, timeout: _pairTime);
    } catch (_) {
      throw const DeckException('Pairing did not finish. Connect again and type the six digits on the Tap Deck\u2019s screen.');
    }
  }

  @override
  Future<DeckLink> connect(String id) async {
    await _ready();
    try {
      try {
        await _reach(id);
      } on DeckException catch (e) {
        // A phone that kept a pairing the device has lost (it was erased) hangs up on every try.
        // Forgetting the old pairing lets them pair again.
        if (e.message != _unreachable || !BleCapabilities.hasSystemPairingApi || await UniversalBle.isPaired(id) != true) {
          rethrow;
        }
        await _quietly(() => UniversalBle.unpair(id));
        await _drop(id);
        await _reach(id);
      }
      await _pair(id);
      if (!await _isTrusted(id)) {
        if (!BleCapabilities.hasSystemPairingApi) {
          throw const DeckException(
            'Pairing did not finish. If this phone or computer was paired before, forget Tap Deck in its Bluetooth settings, then connect again.',
          );
        }
        await _quietly(() => UniversalBle.unpair(id));
        await _drop(id);
        await _reach(id);
        await _pair(id);
        if (!await _isTrusted(id)) {
          throw const DeckException('The Tap Deck did not accept the pairing. Forget it in the Bluetooth settings, then connect again.');
        }
      }
      // Longer packets, where the system lets an app ask for them. The connection stays at its
      // usual pace until an update asks for more (hurry).
      if (BleCapabilities.supportsRequestMtuApi) {
        await _quietly(() async => UniversalBle.requestMtu(id, 515));
      }
      final _UniversalLink link = _UniversalLink(id);
      try {
        await UniversalBle.subscribeNotifications(id, DeckUuids.service, DeckUuids.event);
      } catch (_) {
        await link.close();
        rethrow;
      }
      return link;
    } catch (e) {
      await _quietly(() => UniversalBle.disconnect(id));
      throw e is DeckException ? e : const DeckException(_unreachable);
    }
  }
}

class _UniversalLink implements DeckLink {
  _UniversalLink(this.id) {
    _values = UniversalBle.characteristicValueStream(id, DeckUuids.event).listen(_events.add);
    _connection = UniversalBle.connectionStream(id).listen((bool connected) {
      if (!connected && !_closed.isCompleted) {
        _closed.complete();
      }
    });
  }

  final String id;
  final StreamController<Uint8List> _events = StreamController<Uint8List>.broadcast();
  final Completer<void> _closed = Completer<void>();
  late final StreamSubscription<Uint8List> _values;
  late final StreamSubscription<bool> _connection;

  @override
  Stream<Uint8List> get events => _events.stream;

  @override
  Future<void> get closed => _closed.future;

  @override
  Future<Uint8List> read(String characteristic) =>
      UniversalBle.read(id, DeckUuids.service, characteristic, timeout: const Duration(seconds: 15));

  @override
  Future<void> write(String characteristic, Uint8List value, {required bool reply}) =>
      UniversalBle.write(id, DeckUuids.service, characteristic, value, withoutResponse: !reply);

  @override
  Future<void> hurry(bool on) async {
    if (!BleCapabilities.supportsConnectionPriorityApi || _closed.isCompleted) {
      return;
    }
    try {
      await UniversalBle.requestConnectionPriority(
        id,
        on ? BleConnectionPriority.highPerformance : BleConnectionPriority.balanced,
      );
    } catch (_) {}
  }

  @override
  Future<void> close() async {
    await _values.cancel();
    await _connection.cancel();
    await _events.close();
    if (!_closed.isCompleted) {
      _closed.complete();
    }
    try {
      await UniversalBle.disconnect(id);
    } catch (_) {}
  }
}
