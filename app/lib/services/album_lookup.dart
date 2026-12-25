import 'dart:convert';
import 'dart:typed_data';

import 'package:http/http.dart' as http;

import '../model/album.dart';
import 'itunes_fetch_io.dart' if (dart.library.js_interop) 'itunes_fetch_web.dart';
import 'link_parser.dart';

class LookupException implements Exception {
  const LookupException(this.message);

  final String message;

  @override
  String toString() => message;
}

/// Finds an album's name, artist, track list and cover from its share link.
///
/// Apple Music links are read from Apple's public catalogue lookup. Links from the other
/// services are first matched to the same album in Apple's catalogue through song.link,
/// because that needs no account or key; the card still plays from the service the link
/// came from.
class AlbumLookup {
  AlbumLookup({http.Client? client}) : _client = client ?? http.Client();

  final http.Client _client;

  Future<Album> find(String text) async {
    final String link = text.trim();
    final ShareLink? parsed = parseShareLink(link);
    if (parsed == null) {
      throw const LookupException('That is not a Spotify or Apple Music link.');
    }

    String title = '';
    String artist = '';
    String coverUrl = '';
    List<Track> tracks = <Track>[];
    String? appleId;

    if (parsed.service == MusicService.appleMusic && parsed.kind == 'album') {
      appleId = parsed.id;
    } else {
      try {
        final _Match match = await _songLink(link);
        title = match.title;
        artist = match.artist;
        coverUrl = match.coverUrl;
        appleId = match.appleAlbumId;
      } catch (_) {
        // No match is not fatal: the details can be typed in.
      }
    }

    if (appleId != null) {
      try {
        final Album found = await _appleAlbum(appleId, parsed.country);
        if (title.isEmpty) {
          title = found.title;
        }
        if (artist.isEmpty) {
          artist = found.artist;
        }
        if (found.coverUrl.isNotEmpty) {
          coverUrl = found.coverUrl;
        }
        tracks = found.tracks;
      } catch (_) {
        // Keep whatever song.link gave.
      }
    }

    return Album(
      link: link,
      service: parsed.service,
      kind: parsed.kind,
      title: title,
      artist: artist,
      tracks: tracks,
      coverUrl: coverUrl,
    );
  }

  /// The cover image file. In a browser this only works when the image host allows it.
  Future<Uint8List> cover(String url) async {
    final http.Response response = await _client.get(Uri.parse(url)).timeout(const Duration(seconds: 15));
    if (response.statusCode != 200) {
      throw LookupException('The cover could not be loaded (${response.statusCode}).');
    }
    return response.bodyBytes;
  }

  Future<Album> _appleAlbum(String id, String country) async {
    final Uri uri = Uri.https('itunes.apple.com', '/lookup', <String, String>{
      'id': id,
      'entity': 'song',
      'limit': '200',
      'country': country,
    });
    return parseAppleLookup(await fetchItunes(uri));
  }

  Future<_Match> _songLink(String link) async {
    final Uri uri = Uri.https('api.song.link', '/v1-alpha.1/links', <String, String>{'url': link, 'userCountry': 'US'});
    final http.Response response = await _client.get(uri).timeout(const Duration(seconds: 12));
    if (response.statusCode != 200) {
      throw LookupException('song.link answered ${response.statusCode}.');
    }
    return _parseSongLink(response.body);
  }
}

typedef _Song = ({int disc, int number, Track track});

class _Match {
  const _Match({required this.title, required this.artist, required this.coverUrl, this.appleAlbumId});

  final String title;
  final String artist;
  final String coverUrl;
  final String? appleAlbumId;
}

/// Reads Apple's lookup reply: the first result is the album, the rest are its songs.
Album parseAppleLookup(String body) {
  final Object? decoded = jsonDecode(body);
  final List<Object?> results =
      decoded is Map<String, Object?> ? (decoded['results'] as List<Object?>?) ?? <Object?>[] : <Object?>[];
  String title = '';
  String artist = '';
  String coverUrl = '';
  final List<_Song> songs = <_Song>[];
  for (final Object? item in results) {
    if (item is! Map<String, Object?>) {
      continue;
    }
    if (item['wrapperType'] == 'collection') {
      title = (item['collectionName'] as String?) ?? '';
      artist = (item['artistName'] as String?) ?? '';
      final String art = (item['artworkUrl100'] as String?) ?? '';
      coverUrl = art.replaceFirst('100x100bb', '1200x1200bb');
    } else if (item['wrapperType'] == 'track' && item['kind'] == 'song') {
      songs.add((
        disc: (item['discNumber'] as num?)?.toInt() ?? 1,
        number: (item['trackNumber'] as num?)?.toInt() ?? songs.length + 1,
        track: Track(
          title: (item['trackName'] as String?) ?? '',
          seconds: (((item['trackTimeMillis'] as num?) ?? 0) / 1000).round(),
        ),
      ));
    }
  }
  songs.sort((_Song a, _Song b) {
    return a.disc != b.disc ? a.disc.compareTo(b.disc) : a.number.compareTo(b.number);
  });
  if (title.isEmpty && songs.isEmpty) {
    throw const LookupException('Apple has no album with that number.');
  }
  return Album(
    link: '',
    service: MusicService.appleMusic,
    kind: 'album',
    title: title,
    artist: artist,
    coverUrl: coverUrl,
    tracks: songs.map((_Song s) => s.track).toList(),
  );
}

/// Reads a song.link reply: the name and cover of what was linked, and the id of the same
/// album in Apple's catalogue when there is one.
_Match _parseSongLink(String body) {
  final Object? decoded = jsonDecode(body);
  if (decoded is! Map<String, Object?>) {
    throw const LookupException('song.link sent something unexpected.');
  }
  final Map<String, Object?> entities =
      (decoded['entitiesByUniqueId'] as Map<String, Object?>?) ?? <String, Object?>{};
  final Object? own = entities[decoded['entityUniqueId']];
  String title = '';
  String artist = '';
  String coverUrl = '';
  if (own is Map<String, Object?>) {
    title = (own['title'] as String?) ?? '';
    artist = (own['artistName'] as String?) ?? '';
    coverUrl = (own['thumbnailUrl'] as String?) ?? '';
  }
  String? appleId;
  for (final MapEntry<String, Object?> entry in entities.entries) {
    final Object? value = entry.value;
    if (entry.key.startsWith('ITUNES_ALBUM::') && value is Map<String, Object?>) {
      appleId = value['id']?.toString() ?? entry.key.substring('ITUNES_ALBUM::'.length);
    }
  }
  return _Match(title: title, artist: artist, coverUrl: coverUrl, appleAlbumId: appleId);
}

/// What the song.link reader found, for tests.
({String title, String artist, String coverUrl, String? appleAlbumId}) describeSongLink(String body) {
  final _Match m = _parseSongLink(body);
  return (title: m.title, artist: m.artist, coverUrl: m.coverUrl, appleAlbumId: m.appleAlbumId);
}

/// Turns typed text into a track list: one song per line, an optional length at the end
/// ("Glass Harbor 3:41").
List<Track> parseTrackText(String text) {
  final RegExp length = RegExp(r'^(.*\S)\s+(\d{1,3}):([0-5]\d)$');
  final RegExp number = RegExp(r'^\d{1,2}[.)]?\s+');
  final List<Track> tracks = <Track>[];
  for (final String raw in text.split('\n')) {
    String line = raw.trim();
    if (line.isEmpty) {
      continue;
    }
    int seconds = 0;
    final RegExpMatch? m = length.firstMatch(line);
    if (m != null) {
      line = m.group(1)!;
      seconds = int.parse(m.group(2)!) * 60 + int.parse(m.group(3)!);
    }
    line = line.replaceFirst(number, '');
    tracks.add(Track(title: line, seconds: seconds));
  }
  return tracks;
}

String trackText(List<Track> tracks) {
  return tracks.map((Track t) => t.seconds > 0 ? '${t.title} ${formatDuration(t.seconds)}' : t.title).join('\n');
}
