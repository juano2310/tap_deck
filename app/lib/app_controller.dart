import 'dart:async';
import 'dart:convert';

import 'package:flutter/foundation.dart';
import 'package:shared_preferences/shared_preferences.dart';

import 'model/album.dart';
import 'services/deck_client.dart';

/// The saved cards and the link to the device. Screens listen to it.
class AppController extends ChangeNotifier {
  static const String _cardsKey = 'cards';
  static const String _hostKey = 'deckHost';
  static const String defaultHost = 'tapdeck.local';

  List<Album> cards = <Album>[];
  String host = defaultHost;

  /// Last status the device gave, null until it has answered.
  DeckStatus? deck;

  /// Why the device could not be reached, null while it answers.
  String? deckError;

  Timer? _timer;
  bool _paused = false;
  bool _asking = false;

  /// A page from an https address may not talk to the device's plain http one, so the web
  /// site can only use Bluetooth.
  bool get bluetoothOnly => kIsWeb && Uri.base.scheme == 'https';

  /// Stops asking for the status while the device takes an update.
  void pausePolling(bool paused) {
    _paused = paused;
    if (!paused) {
      unawaited(refreshDeck());
    }
  }

  DeckClient get client => DeckClient(host);

  Future<void> load() async {
    final SharedPreferences prefs = await SharedPreferences.getInstance();
    host = prefs.getString(_hostKey) ?? defaultHost;
    final String? raw = prefs.getString(_cardsKey);
    if (raw != null) {
      try {
        final Object? decoded = jsonDecode(raw);
        if (decoded is List<Object?>) {
          cards = decoded.whereType<Map<String, Object?>>().map(Album.fromJson).toList();
        }
      } catch (_) {
        cards = <Album>[];
      }
    }
    notifyListeners();
    unawaited(refreshDeck());
    _timer ??= Timer.periodic(const Duration(seconds: 3), (Timer t) => refreshDeck());
  }

  Future<void> _saveCards() async {
    final SharedPreferences prefs = await SharedPreferences.getInstance();
    await prefs.setString(_cardsKey, jsonEncode(cards.map((Album a) => a.toJson()).toList()));
  }

  /// Adds the card, or replaces the one with the same link.
  Future<void> saveCard(Album album) async {
    final int at = cards.indexWhere((Album a) => a.link == album.link);
    if (at >= 0) {
      cards[at] = album;
    } else {
      cards.insert(0, album);
    }
    notifyListeners();
    await _saveCards();
  }

  Future<void> removeCard(Album album) async {
    cards.removeWhere((Album a) => a.link == album.link);
    notifyListeners();
    await _saveCards();
  }

  Future<void> setHost(String address) async {
    host = DeckClient.cleanHost(address);
    if (host.isEmpty) {
      host = defaultHost;
    }
    deck = null;
    deckError = null;
    notifyListeners();
    final SharedPreferences prefs = await SharedPreferences.getInstance();
    await prefs.setString(_hostKey, host);
    await refreshDeck();
  }

  Future<void> refreshDeck() async {
    if (_asking || _paused) {
      return;
    }
    if (bluetoothOnly) {
      deckError = 'This web page reaches the Tap Deck over Bluetooth only.';
      notifyListeners();
      return;
    }
    _asking = true;
    try {
      final DeckStatus answer = await client.status();
      deck = answer;
      deckError = null;
    } on DeckException catch (e) {
      deck = _paused ? deck : null;
      deckError = e.message;
    } catch (_) {
      deck = _paused ? deck : null;
      deckError = 'No answer from $host.';
    }
    _asking = false;
    if (_paused) {
      return; // an answer from before the update started
    }
    notifyListeners();
  }

  @override
  void dispose() {
    _timer?.cancel();
    super.dispose();
  }
}
