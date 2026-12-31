import 'dart:async';
import 'dart:convert';
import 'dart:math' as math;
import 'dart:typed_data';

import 'package:crypto/crypto.dart';
import 'package:http/http.dart' as http;

class DeckException implements Exception {
  const DeckException(this.message);

  final String message;

  @override
  String toString() => message;
}

class DeckRoom {
  const DeckRoom({required this.uuid, required this.name, required this.selected});

  final String uuid;
  final String name;
  final bool selected;
}

/// What the device reports on /api/status.
class DeckStatus {
  const DeckStatus({
    required this.version,
    required this.board,
    required this.ip,
    required this.setupMode,
    required this.network,
    required this.readerFound,
    required this.speakersFound,
    required this.roomName,
    required this.playState,
    required this.title,
    required this.artist,
    required this.album,
    required this.cardPresent,
    required this.cardLink,
    required this.writeState,
    required this.writeMessage,
    this.shuffle,
    this.volume,
    this.brightness = '',
    this.use = '',
    this.mister = '',
    this.misterConnected = false,
    this.gameRunning = false,
    this.gameTitle = '',
    this.gameSystem = '',
    this.gameInFront,
  });

  final String version;

  /// Which firmware fits, empty for firmware from before 0.2.0.
  final String board;
  final String ip;
  final bool setupMode;
  final String network;
  final bool readerFound;
  final bool speakersFound;
  final String roomName;

  /// stopped, playing, paused, loading
  final String playState;
  final String title;
  final String artist;
  final String album;
  final bool cardPresent;
  final String cardLink;

  /// idle, armed, done, failed
  final String writeState;
  final String writeMessage;

  /// Songs play in mixed order, and those of the next card will too. Null for firmware that cannot do it.
  final bool? shuffle;

  /// The room's volume, 0 to 100, and -1 while the speaker has not said it. Null for firmware that
  /// cannot set it.
  final int? volume;

  /// high, medium, low or night; empty for firmware from before there was a choice.
  final String brightness;

  /// music, games or both; empty for firmware from before there was a choice.
  final String use;

  /// The MiSTer's address, empty when none was set.
  final String mister;
  final bool misterConnected;
  final bool gameRunning;
  final String gameTitle;
  final String gameSystem;

  /// While a game and music run at once: the screen shows the game. Null for firmware from before this
  /// could be chosen here.
  final bool? gameInFront;

  static DeckStatus fromJson(Map<String, Object?> j) {
    Map<String, Object?> part(String key) => (j[key] as Map<String, Object?>?) ?? <String, Object?>{};
    final Map<String, Object?> wifi = part('wifi');
    final Map<String, Object?> room = part('room');
    final Map<String, Object?> track = part('track');
    final Map<String, Object?> card = part('card');
    final Map<String, Object?> write = part('write');
    final Map<String, Object?> mister = part('mister');
    final Map<String, Object?> game = part('game');
    return DeckStatus(
      version: (j['version'] as String?) ?? '',
      board: (j['board'] as String?) ?? '',
      ip: (j['ip'] as String?) ?? '',
      setupMode: (wifi['ap'] as bool?) ?? false,
      network: (wifi['ssid'] as String?) ?? '',
      readerFound: (j['reader'] as bool?) ?? false,
      speakersFound: (j['speakers'] as bool?) ?? false,
      roomName: (room['name'] as String?) ?? '',
      playState: (j['state'] as String?) ?? 'stopped',
      title: (track['title'] as String?) ?? '',
      artist: (track['artist'] as String?) ?? '',
      album: (track['album'] as String?) ?? '',
      cardPresent: (card['present'] as bool?) ?? false,
      cardLink: (card['link'] as String?) ?? '',
      writeState: (write['state'] as String?) ?? 'idle',
      writeMessage: (write['message'] as String?) ?? '',
      shuffle: j['shuffle'] as bool?,
      volume: (j['volume'] as num?)?.toInt(),
      brightness: (j['brightness'] as String?) ?? '',
      use: (j['use'] as String?) ?? '',
      mister: (mister['address'] as String?) ?? '',
      misterConnected: (mister['connected'] as bool?) ?? false,
      gameRunning: (game['running'] as bool?) ?? false,
      gameTitle: (game['title'] as String?) ?? '',
      gameSystem: (game['system'] as String?) ?? '',
      gameInFront: game['front'] as bool?,
    );
  }
}

/// The device's HTTP API (firmware/tapdeck/web.cpp). Requests are plain form posts, so a
/// browser sends them without a pre-flight.
class DeckClient {
  DeckClient(String address, {http.Client? client})
      : host = cleanHost(address),
        _client = client ?? http.Client();

  final String host;
  final http.Client _client;

  static String cleanHost(String address) {
    String h = address.trim();
    h = h.replaceFirst(RegExp(r'^https?://'), '');
    final int slash = h.indexOf('/');
    if (slash >= 0) {
      h = h.substring(0, slash);
    }
    return h;
  }

  Uri _uri(String path) => Uri.parse('http://$host$path');

  Future<Object?> _read(Future<http.Response> request, {Duration limit = const Duration(seconds: 6)}) async {
    final http.Response response;
    try {
      response = await request.timeout(limit);
    } catch (_) {
      throw DeckException('No answer from $host.');
    }
    Object? body;
    try {
      body = jsonDecode(utf8.decode(response.bodyBytes));
    } catch (_) {
      body = null;
    }
    if (response.statusCode != 200) {
      final String message =
          body is Map<String, Object?> ? (body['error'] as String?) ?? 'The device refused it.' : 'The device refused it.';
      throw DeckException(message);
    }
    return body;
  }

  Future<Object?> _post(String path, Map<String, String> fields) => _read(_client.post(_uri(path), body: fields));

  Future<DeckStatus> status({Duration limit = const Duration(seconds: 6)}) async {
    final Object? body = await _read(_client.get(_uri('/api/status')), limit: limit);
    if (body is! Map<String, Object?>) {
      throw DeckException('$host is not a Tap Deck.');
    }
    return DeckStatus.fromJson(body);
  }

  Future<List<DeckRoom>> rooms() async {
    final Object? body = await _read(_client.get(_uri('/api/rooms')));
    final List<DeckRoom> rooms = <DeckRoom>[];
    if (body is List<Object?>) {
      for (final Object? item in body) {
        if (item is Map<String, Object?>) {
          rooms.add(DeckRoom(
            uuid: (item['uuid'] as String?) ?? '',
            name: (item['name'] as String?) ?? '',
            selected: (item['selected'] as bool?) ?? false,
          ));
        }
      }
    }
    return rooms;
  }

  Future<void> selectRoom(String uuid) => _post('/api/room', <String, String>{'uuid': uuid});

  /// Asks the device to write [link] to the next card placed on its pad.
  Future<void> armWrite(String link) => _post('/api/write', <String, String>{'url': link});

  Future<void> cancelWrite() => _post('/api/write/cancel', <String, String>{});

  Future<void> play(String link) => _post('/api/play', <String, String>{'url': link});

  /// play, pause, next or previous
  Future<void> transport(String action) => _post('/api/transport', <String, String>{'action': action});

  /// Plays the songs in mixed order, or in their own. The one that plays goes on.
  Future<void> setShuffle({required bool on}) => _post('/api/shuffle', <String, String>{'state': on ? 'on' : 'off'});

  /// Ends the game on the MiSTer, without saving it.
  Future<void> stopGame() => _post('/api/game', <String, String>{'action': 'stop'});

  /// What the screen shows while a game and music run at once.
  Future<void> showOnScreen({required bool game}) =>
      _post('/api/show', <String, String>{'what': game ? 'game' : 'music'});

  /// The volume of the room, and of the rooms grouped with it: 0 to 100.
  Future<void> setVolume(int level) => _post('/api/volume', <String, String>{'level': '$level'});

  /// How bright the screen is: high, medium, low or night. At once, without a restart.
  Future<void> setBrightness(String level) => _post('/api/brightness', <String, String>{'level': level});

  /// What the device is for (music, games or both) and where the MiSTer is. It restarts.
  Future<void> setUse(String use, String mister) =>
      _post('/api/games', <String, String>{'use': use, 'mister': mister});

  /// Installs [image]. The device checks it, answers, and restarts with it.
  Future<void> update(Uint8List image, void Function(double done) onProgress) async {
    final http.StreamedRequest request = http.StreamedRequest('POST', _uri('/api/update'))
      ..contentLength = image.length
      ..headers['Content-Type'] = 'application/octet-stream'
      ..headers['X-Tap-Deck'] = '1'
      ..headers['X-Sha256'] = sha256.convert(image).toString();
    Stream<List<int>> pieces() async* {
      const int piece = 4096;
      for (int at = 0; at < image.length; at += piece) {
        yield Uint8List.sublistView(image, at, math.min(at + piece, image.length));
        onProgress(math.min(1, (at + piece) / image.length));
      }
    }

    final Future<http.Response> answer = _client.send(request).then(http.Response.fromStream);
    unawaited(request.sink.addStream(pieces()).then((_) => request.sink.close()).catchError((Object _) {}));
    await _read(answer, limit: const Duration(minutes: 4));
  }

  Future<void> joinWifi(String ssid, String password) =>
      _post('/api/wifi', <String, String>{'ssid': ssid, 'pass': password});
}
