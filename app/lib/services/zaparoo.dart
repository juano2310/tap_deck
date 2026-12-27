import 'dart:async';
import 'dart:convert';

import 'package:web_socket_channel/web_socket_channel.dart';

import '../model/album.dart';

class ZaparooException implements Exception {
  const ZaparooException(this.message);

  final String message;

  @override
  String toString() => message;
}

/// A game in the MiSTer's media database.
class Game {
  const Game({
    required this.script,
    required this.name,
    required this.system,
    this.mediaId,
    this.hasCover = false,
    this.year = '',
  });

  /// The text for the card, as Zaparoo gives it: "@SNES/Title (region:us)".
  final String script;

  /// The file's name without its ending: "Title (USA) (Rev 1)".
  final String name;
  final String system;
  final int? mediaId;
  final bool hasCover;
  final String year;

  /// The name without what stands in brackets after it.
  String get title => gameTitle(name);

  /// What stands in brackets: the region, the version.
  String get version => name.substring(title.length).replaceAll(RegExp(r'[()\[\]]+'), ' ').replaceAll(RegExp(r'\s+'), ' ').trim();

  /// The card for this game. [cover] is an image address or a data: address.
  Album card({String cover = ''}) => gameCard(script: script, title: title, system: system, year: year, cover: cover);
}

Album gameCard({
  required String script,
  required String title,
  required String system,
  String year = '',
  String cover = '',
}) {
  return Album(
    link: script,
    service: MusicService.spotify, // not used for a game: see Album.isGame
    kind: Album.gameKind,
    title: title,
    artist: system,
    tracks: const <Track>[],
    coverUrl: cover,
    facts: <String, String>{if (year.isNotEmpty) 'Year': year},
  );
}

String gameTitle(String name) {
  final int end = name.indexOf(RegExp(r'\s*[(\[]'));
  return end > 0 ? name.substring(0, end) : name;
}

/// True for text that starts a game: "@System/Title" or a launch command. The device has the same
/// rule in zapmsg.cpp.
bool isGameText(String text) {
  final String s = text.trim();
  if (s.length > 400 || s.contains('||') || s.contains('\n')) {
    return false;
  }
  if (s.startsWith('**launch')) {
    return s.length > 9;
  }
  final int slash = s.indexOf('/');
  return s.startsWith('@') && slash > 1 && slash + 1 < s.length;
}

/// A card for text that was typed in: the name and the system are taken from it.
Album cardFromText(String text) {
  final String s = text.trim();
  final int slash = s.indexOf('/');
  if (s.startsWith('@')) {
    return gameCard(script: s, title: gameTitle(s.substring(slash + 1)), system: s.substring(1, slash));
  }
  final int colon = s.indexOf(':');
  final String rest = colon < 0 ? '' : s.substring(colon + 1).split('?').first;
  return gameCard(script: s, title: gameTitle(rest.split('/').last), system: 'MiSTer');
}

/// Asks Zaparoo Core on the MiSTer. It takes requests from other machines over a WebSocket only.
class Zaparoo {
  /// [ask] sends one request and gives its result; tests bring their own.
  Zaparoo(this.address, {Future<Object?> Function(String method, Map<String, Object?> params)? ask}) : _own = ask;

  static const int port = 7497;

  /// "mister.local", "192.168.1.60", or either with a port.
  final String address;
  final Future<Object?> Function(String method, Map<String, Object?> params)? _own;

  Uri get uri {
    final String host = address.contains(':') ? address : '$address:$port';
    return Uri.parse('ws://$host/api/v0.1');
  }

  Future<Object?> _ask(String method, Map<String, Object?> params) {
    final Future<Object?> Function(String method, Map<String, Object?> params)? own = _own;
    return own != null ? own(method, params) : _send(method, params);
  }

  Future<Object?> _send(String method, Map<String, Object?> params) async {
    final String silent = 'No answer from Zaparoo at $address. Is the MiSTer on?';
    final WebSocketChannel channel;
    try {
      channel = WebSocketChannel.connect(uri);
      await channel.ready.timeout(const Duration(seconds: 6));
    } catch (_) {
      throw ZaparooException(silent);
    }
    try {
      channel.sink.add(jsonEncode(<String, Object?>{'jsonrpc': '2.0', 'id': 'app', 'method': method, 'params': params}));
      // Zaparoo also tells what goes on; only the message with the id is the answer.
      await for (final Object? raw in channel.stream.timeout(const Duration(seconds: 15))) {
        if (raw is! String) {
          continue;
        }
        final Object? message = jsonDecode(raw);
        if (message is! Map<String, Object?> || message['id'] != 'app') {
          continue;
        }
        final Object? error = message['error'];
        if (error is Map<String, Object?>) {
          throw ZaparooException('Zaparoo says: ${error['message'] ?? 'no'}');
        }
        return message['result'];
      }
      throw ZaparooException(silent);
    } on ZaparooException {
      rethrow;
    } catch (_) {
      throw ZaparooException(silent);
    } finally {
      unawaited(channel.sink.close().then((Object? _) {}, onError: (Object _) {}));
    }
  }

  Future<List<Game>> search(String query) async {
    return parseGames(await _ask('media.search', <String, Object?>{'query': query, 'maxResults': 50}));
  }

  /// The game's picture as a data: address, empty when the MiSTer has none.
  Future<String> cover(Game game) async {
    final int? id = game.mediaId;
    if (id == null || !game.hasCover) {
      return '';
    }
    try {
      final Object? result = await _ask('media.image', <String, Object?>{'mediaId': id, 'maxSize': 512});
      if (result is Map<String, Object?>) {
        final Object? data = result['data'];
        final Object? type = result['contentType'];
        if (data is String && data.isNotEmpty) {
          return 'data:${type is String ? type : 'image/jpeg'};base64,$data';
        }
      }
    } on ZaparooException catch (_) {
      // The card can do without.
    }
    return '';
  }
}

/// Reads the result of media.search.
List<Game> parseGames(Object? result) {
  final Object? list = result is Map<String, Object?> ? result['results'] : null;
  final List<Game> games = <Game>[];
  if (list is! List<Object?>) {
    return games;
  }
  final Set<String> seen = <String>{};
  for (final Object? item in list) {
    if (item is! Map<String, Object?>) {
      continue;
    }
    final Object? script = item['zapScript'];
    final Object? name = item['name'];
    if (script is! String || script.isEmpty || name is! String || !seen.add(script)) {
      continue;
    }
    final Object? system = item['system'];
    String systemName = '';
    if (system is Map<String, Object?>) {
      systemName = '${system['name'] ?? system['id'] ?? ''}';
    }
    String year = '';
    final Object? tags = item['tags'];
    if (tags is List<Object?>) {
      for (final Object? tag in tags) {
        if (tag is Map<String, Object?> && tag['type'] == 'year') {
          year = '${tag['tag'] ?? ''}';
        }
      }
    }
    games.add(Game(
      script: script,
      name: name,
      system: systemName,
      mediaId: (item['mediaId'] as num?)?.toInt(),
      hasCover: item['hasCover'] == true,
      year: year,
    ));
  }
  return games;
}
