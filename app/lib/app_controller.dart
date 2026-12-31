import 'dart:async';
import 'dart:convert';

import 'package:flutter/foundation.dart';
import 'package:shared_preferences/shared_preferences.dart';

import 'model/album.dart';
import 'services/deck_client.dart';
import 'services/firmware_feed.dart';

/// Which of the saved cards the list shows.
enum CardFilter { all, music, games }

/// The saved cards and the link to the device. Screens listen to it.
class AppController extends ChangeNotifier {
  /// [open] makes the link to an address, [feed] knows the newest firmware; tests bring their own.
  AppController({DeckClient Function(String address)? open, FirmwareFeed? feed})
      : _open = open ?? DeckClient.new,
        feed = feed ?? FirmwareFeed();

  final DeckClient Function(String address) _open;
  final FirmwareFeed feed;

  static const String _cardsKey = 'cards';
  static const String _hostKey = 'deckHost';
  static const String _serviceKey = 'service';
  static const String _misterKey = 'mister';
  static const String defaultHost = 'tapdeck.local';

  List<Album> cards = <Album>[];

  CardFilter _filter = CardFilter.all;

  /// There is something to choose between only while there are cards of both kinds.
  bool get mixed => cards.any((Album a) => a.isGame) && cards.any((Album a) => !a.isGame);

  CardFilter get filter => mixed ? _filter : CardFilter.all;

  List<Album> get shownCards => switch (filter) {
        CardFilter.all => cards,
        CardFilter.music => cards.where((Album a) => !a.isGame).toList(),
        CardFilter.games => cards.where((Album a) => a.isGame).toList(),
      };

  void setFilter(CardFilter choice) {
    _filter = choice;
    notifyListeners();
  }

  String host = defaultHost;

  /// Where new cards play from: the last choice made.
  MusicService service = MusicService.spotify;

  /// The MiSTer's address as typed in the app, empty when none was.
  String _mister = '';

  /// Where games are searched: the address typed here, or else the one the device has.
  String get misterAddress => _mister.isNotEmpty ? _mister : (deck?.mister ?? '');

  Future<void> setMister(String address) async {
    final String clean = DeckClient.cleanHost(address);
    if (clean == misterAddress) {
      return;
    }
    _mister = clean;
    final SharedPreferences prefs = await SharedPreferences.getInstance();
    await prefs.setString(_misterKey, clean);
  }

  /// Last status the device gave, null until it has answered.
  DeckStatus? deck;

  /// Why the device could not be reached, null while it answers.
  String? deckError;

  FirmwareRelease? _release;
  bool _looking = false;
  DateTime? _lookAgain;

  /// The version the device can be updated to, null when it has the newest or that is not known. A build from
  /// source is left alone: who made it does not want to be reminded of the release. The device screen offers it.
  String? get newFirmware {
    final FirmwareRelease? release = _release;
    final DeckStatus? now = deck;
    if (release == null || now == null || !release.files.containsKey(now.board)) {
      return null;
    }
    return FirmwareFeed.isRelease(now.version) && FirmwareFeed.isNewer(release.version, now.version)
        ? release.version
        : null;
  }

  /// Looks for newer firmware when a device answers, and now and then while the app stays open.
  Future<void> _lookForFirmware(DeckStatus now) async {
    final DateTime? due = _lookAgain;
    if (_looking || now.board.isEmpty || now.setupMode || !FirmwareFeed.isRelease(now.version)) {
      return;
    }
    if (due != null && DateTime.now().isBefore(due)) {
      return;
    }
    _looking = true;
    Duration pause = const Duration(hours: 6);
    try {
      _release = await feed.latest();
      notifyListeners();
    } on DeckException catch (_) {
      pause = const Duration(minutes: 10); // no internet, for example
    }
    _lookAgain = DateTime.now().add(pause);
    _looking = false;
  }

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

  /// The number the device gave for itself, while it answers there. Asking by number skips the
  /// look-up of the ".local" name, which a phone does again for every request and which is slow.
  String? _number;
  DeckClient? _client;

  /// The link to the device, the same one until the address changes.
  DeckClient get client {
    final String address = _number ?? host;
    final DeckClient? open = _client;
    if (open != null && open.host == address) {
      return open;
    }
    return _client = _open(address);
  }

  Future<void> load() async {
    final SharedPreferences prefs = await SharedPreferences.getInstance();
    host = prefs.getString(_hostKey) ?? defaultHost;
    _mister = prefs.getString(_misterKey) ?? '';
    final String? played = prefs.getString(_serviceKey);
    service = MusicService.values.firstWhere((MusicService s) => s.name == played, orElse: () => service);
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

  Future<void> setService(MusicService choice) async {
    service = choice;
    final SharedPreferences prefs = await SharedPreferences.getInstance();
    await prefs.setString(_serviceKey, choice.name);
  }

  Future<void> setHost(String address) async {
    host = DeckClient.cleanHost(address);
    if (host.isEmpty) {
      host = defaultHost;
    }
    deck = null;
    deckError = null;
    _number = null;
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
      DeckStatus answer;
      if (_number == null) {
        answer = await client.status();
      } else {
        try {
          answer = await client.status(limit: const Duration(seconds: 3));
        } on DeckException catch (_) {
          _number = null; // it may have a new number: find it by name again
          answer = await client.status();
        }
      }
      deck = answer;
      deckError = null;
      // Only a ".local" name says for sure that the phone is on the device's own network.
      _number = host.endsWith('.local') && !answer.setupMode && answer.ip.isNotEmpty ? answer.ip : null;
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
    final DeckStatus? now = deck;
    if (now != null) {
      unawaited(_lookForFirmware(now));
    }
  }

  @override
  void dispose() {
    _timer?.cancel();
    super.dispose();
  }
}
