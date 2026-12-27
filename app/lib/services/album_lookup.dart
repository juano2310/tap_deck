import 'dart:convert';
import 'dart:typed_data';

import 'package:flutter/foundation.dart' show kIsWeb;
import 'package:http/http.dart' as http;

import '../card/card_layout.dart';
import '../model/album.dart';
import 'itunes_fetch_io.dart' if (dart.library.js_interop) 'itunes_fetch_web.dart';
import 'link_parser.dart';

class LookupException implements Exception {
  const LookupException(this.message);

  final String message;

  @override
  String toString() => message;
}

/// One line of a search: enough to choose by. [AlbumLookup.open] fetches the rest.
class Found {
  const Found({
    required this.source,
    required this.kind,
    required this.id,
    required this.title,
    required this.artist,
    this.coverUrl = '',
    this.year = '',
    this.count = 0,
  });

  /// The catalogue it was found in: Apple Music or Deezer.
  final MusicService source;

  /// album or playlist.
  final String kind;
  final String id;
  final String title;

  /// Who made it; for a playlist, whose it is.
  final String artist;

  /// A small cover, for the list.
  final String coverUrl;
  final String year;
  final int count;
}

/// Finds albums and playlists, by name or from a share link, without an account or a key.
///
/// - Apple Music: Apple's public catalogue. Albums only; it does not search playlists.
/// - Deezer: Deezer's public catalogue, albums and playlists.
/// - Spotify and Tidal: neither can be searched without an account. Albums are looked for in
///   Apple's catalogue, and [linkFor] asks MusicBrainz for the same album's link.
class AlbumLookup {
  AlbumLookup({
    http.Client? client,
    Future<String> Function(Uri uri)? fetch,
    this.country = 'us',
    this.pause = const Duration(milliseconds: 1100),
  })  : _client = client ?? http.Client(),
        _fetch = fetch ?? fetchItunes;

  final http.Client _client;

  /// Reads Apple's and Deezer's catalogues, which a browser has to load as scripts.
  final Future<String> Function(Uri uri) _fetch;

  /// The Apple store to look in, two letters.
  final String country;

  /// MusicBrainz asks for no more than one question a second.
  final Duration pause;

  /// True when [service] can be searched for [kind] from here.
  static bool canSearch(MusicService service, String kind) => kind == 'album' || service == MusicService.deezer;

  /// The Apple store for a country code as a phone gives it: two letters, or else the US one.
  static String store(String? code) {
    final String lower = (code ?? '').toLowerCase();
    return RegExp(r'^[a-z]{2}$').hasMatch(lower) ? lower : 'us';
  }

  /// Albums or playlists by name, what was asked for first.
  Future<List<Found>> search(String text, {required MusicService service, String kind = 'album'}) async {
    if (!canSearch(service, kind)) {
      throw LookupException('${service.label} cannot be searched for a $kind from here.');
    }
    if (service == MusicService.deezer) {
      final List<Found> found = parseDeezerSearch(
        await _fetch(Uri.https('api.deezer.com', '/search/$kind', <String, String>{'q': text, 'limit': '50'})),
        kind,
      );
      // Playlists stay in Deezer's order: it does not tell how much one is played.
      return kind == 'album'
          ? rankFound(text, found, popularity: await _popularity(text))
          : found.take(30).toList();
    }
    return _searchApple(text);
  }

  /// Albums in Apple's catalogue.
  ///
  /// Apple's album search leaves out well known albums: for "nirvana nevermind" it gives
  /// tributes and covers, and not the album. So the albums of the songs that match count
  /// too, and Deezer, which does find it, tells which album and artist are meant. When Apple
  /// has not named that album yet, it is taken from the list of all albums of the artist.
  Future<List<Found>> _searchApple(String text) async {
    final List<String?> replies = await Future.wait(<Future<String?>>[
      _ask(_appleSearch(text, 'album', 200)),
      _ask(_appleSearch(text, 'song', 100)),
      _askDeezer('/search/album', <String, String>{'q': text, 'limit': '50'}),
      _askDeezer('/search/track', <String, String>{'q': text, 'order': 'RANKING', 'limit': '100'}),
    ]);
    final String? albums = replies[0];
    final String? songs = replies[1];
    if (albums == null && songs == null) {
      throw const LookupException('Apple did not answer. Wait a minute and try again.');
    }
    final Map<String, int> popularity = parsePopularity(replies[3] ?? '{}');
    List<Found> known = <Found>[];
    try {
      known = rankFound(text, parseDeezerSearch(replies[2] ?? '{}', 'album'), popularity: popularity, most: 50);
    } catch (_) {
      // Then Apple's own answers have to do.
    }

    final Set<String> asked = _wordsIn(text).toSet();
    known = <Found>[...known.where((Found f) => _missing(asked, f) == 0)];
    final Found? best = known.isEmpty ? null : known.first;
    // The most played album is not always the one that is meant: "the wall" is also in
    // "Off the Wall". So the one that is called just that has to be in the list as well.
    final List<Found> wanted = <Found>[
      if (best != null) best,
      ...known.skip(1).where((Found f) => _nameOf(f).every(asked.contains)).take(1),
    ];
    final List<Found> bySong = parseAppleSearch(songs ?? '{}');
    String artist = best?.artist ?? '';
    if (artist.isEmpty) {
      for (final Found f in bySong) {
        final List<String> who = _wordsIn(f.artist);
        if (who.isNotEmpty && who.every(asked.contains)) {
          artist = f.artist;
          break;
        }
      }
    }

    final List<Found> found = <Found>[...parseAppleSearch(albums ?? '{}')];
    List<Found> absent(List<Found> list) => <Found>[
          for (final Found w in wanted)
            if (!list.any((Found f) => _edition(f) == _edition(w))) w,
        ];
    final bool onlyArtist = artist.isNotEmpty && asked.every(_wordsIn(artist).contains);
    final Set<String> artists = <String>{
      if (artist.isNotEmpty && (onlyArtist || wanted.isEmpty)) artist,
      for (final Found f in absent(<Found>[...found, ...bySong]))
        if (f.artist.isNotEmpty) f.artist,
    };
    if (artists.isNotEmpty) {
      final Set<String> ids = <String>{};
      for (final String name in artists) {
        // Several artists can have one name.
        ids.addAll(_artistIds(await _ask(_appleSearch(name, 'musicArtist', 25)), name).take(3));
        ids.addAll(_artistIds(songs, name).take(2));
      }
      if (ids.isNotEmpty) {
        final String? all = await _ask(Uri.https('itunes.apple.com', '/lookup', <String, String>{
          'id': ids.join(','),
          'entity': 'album',
          'limit': '200',
          'country': country,
        }));
        found.addAll(parseAppleSearch(all ?? '{}'));
      }
    }
    found.addAll(bySong);
    for (final Found f in absent(found)) {
      found.addAll(await _byBarcode(f));
    }
    if (artist.isNotEmpty) {
      // The words alone do not reach all albums of the artist.
      popularity.addAll(await _popularity('artist:"${artist.replaceAll('"', ' ')}"', and: popularity));
    }

    final Set<String> seen = <String>{};
    return rankFound(text, found.where((Found f) => seen.add(f.id)).toList(), known: known, popularity: popularity);
  }

  /// How much albums are played, from the most played songs that match [text]. Higher than
  /// what [and] says already, or the same.
  Future<Map<String, int>> _popularity(String text, {Map<String, int> and = const <String, int>{}}) async {
    final Map<String, int> found = parsePopularity(
      await _askDeezer('/search/track', <String, String>{'q': text, 'order': 'RANKING', 'limit': '100'}) ?? '{}',
    );
    and.forEach((String album, int rank) {
      if (rank > (found[album] ?? 0)) {
        found[album] = rank;
      }
    });
    return found;
  }

  /// A reply of Deezer where it only helps: it is not waited for long.
  Future<String?> _askDeezer(String path, Map<String, String> query) {
    return _ask(Uri.https('api.deezer.com', path, query)).timeout(const Duration(seconds: 5), onTimeout: () => null);
  }

  /// An album of Deezer in Apple's catalogue, by the barcode of the record.
  Future<List<Found>> _byBarcode(Found album) async {
    try {
      final Object? page = jsonDecode(await _fetch(Uri.https('api.deezer.com', '/album/${album.id}')));
      final String code = page is Map<String, Object?> ? _text(page['upc']) : '';
      if (code.isEmpty) {
        return <Found>[];
      }
      return parseAppleSearch(await _fetch(Uri.https('itunes.apple.com', '/lookup', <String, String>{
        'upc': code,
        'entity': 'album',
        'country': country,
      })));
    } catch (_) {
      return <Found>[];
    }
  }

  Uri _appleSearch(String text, String entity, int limit) {
    return Uri.https('itunes.apple.com', '/search', <String, String>{
      'term': text,
      'media': 'music',
      'entity': entity,
      'limit': '$limit',
      'country': country,
    });
  }

  /// A reply, or null when there is none: one source of several can fail.
  Future<String?> _ask(Uri uri) async {
    try {
      return await _fetch(uri);
    } catch (_) {
      return null;
    }
  }

  /// Everything about a line of a search: the songs, the large cover, the link.
  Future<Album> open(Found found) async {
    return found.source == MusicService.deezer
        ? await _deezer(found.kind, found.id)
        : await _ranked(await _apple(found.id, country, kind: found.kind));
  }

  /// What a share link leads to. What cannot be found out stays empty, to be typed in.
  Future<Album> find(String text) async {
    final String link = text.trim();
    final ShareLink? parsed = parseShareLink(link);
    if (parsed == null) {
      throw const LookupException('That is not a link to Spotify, Apple Music, Tidal or Deezer.');
    }
    Album album = Album(
      link: link,
      service: parsed.service,
      kind: parsed.kind,
      title: '',
      artist: '',
      tracks: const <Track>[],
    );
    try {
      switch (parsed.service) {
        case MusicService.appleMusic:
          if (parsed.kind != 'playlist') {
            album = await _ranked((await _apple(parsed.id, parsed.country, kind: parsed.kind)).copyWith(link: link));
          }
        case MusicService.deezer:
          album = (await _deezer(parsed.kind, parsed.id)).copyWith(link: link);
        case MusicService.spotify:
        case MusicService.tidal:
          album = await _ranked(await _elsewhere(album, parsed));
      }
    } catch (_) {
      // Not fatal: the card plays from its link, and the details can be typed in.
    }
    return album;
  }

  /// The link to [album] at [service], or null when MusicBrainz does not know one for a
  /// release of the same name with the same number of songs. Another edition would not
  /// match the print.
  Future<String?> linkFor(Album album, MusicService service) async {
    try {
      // A well known album has hundreds of releases. The search narrows them down to the
      // ones that are streamed and have this many songs.
      final Object? list = jsonDecode(await _brainz('release', <String, String>{
        'query': 'release:"${_words(album.title)}" AND artist:"${_words(album.artist)}"'
            ' AND format:"Digital Media" AND tracks:${album.tracks.length}',
        'limit': '10',
      }));
      final String wanted = _plain(album.title);
      int asked = 0;
      for (final Map<String, Object?> release in _maps(list, 'releases')) {
        final String id = _text(release['id']);
        if (id.isEmpty || _plain(_text(release['title'])) != wanted) {
          continue;
        }
        if (asked++ == 3) {
          break; // every question takes a second
        }
        await Future<void>.delayed(pause);
        final Object? one = jsonDecode(await _brainz('release/$id', <String, String>{'inc': 'url-rels'}));
        for (final Map<String, Object?> relation in _maps(one, 'relations')) {
          final Object? url = relation['url'];
          final ShareLink? link = url is Map<String, Object?> ? parseShareLink(_text(url['resource'])) : null;
          if (link != null && link.service == service && link.kind == 'album') {
            return service == MusicService.tidal
                ? 'https://tidal.com/album/${link.id}'
                : 'https://open.spotify.com/album/${link.id}';
          }
        }
      }
    } catch (_) {
      // Not found, or not reachable: the link can be pasted.
    }
    return null;
  }

  /// Where a person can look for it, for a service that cannot be searched from here.
  static Uri searchPage(MusicService service, String kind, String text) {
    final String words = text.trim();
    return switch (service) {
      MusicService.spotify => Uri(
          scheme: 'https',
          host: 'open.spotify.com',
          pathSegments: <String>['search', if (words.isNotEmpty) words, if (words.isNotEmpty) '${kind}s'],
        ),
      MusicService.appleMusic => Uri.https('music.apple.com', '/search', <String, String>{'term': words}),
      MusicService.tidal => Uri.https('tidal.com', '/search', <String, String>{'q': words}),
      MusicService.deezer => Uri(
          scheme: 'https',
          host: 'www.deezer.com',
          pathSegments: <String>['search', if (words.isNotEmpty) words, if (words.isNotEmpty) kind],
        ),
    };
  }

  /// The cover image file. In a browser this only works when the image host allows it.
  Future<Uint8List> cover(String url) async {
    if (url.startsWith('data:')) {
      return UriData.parse(url).contentAsBytes(); // a game's, kept with its card
    }
    final http.Response response = await _client.get(Uri.parse(url)).timeout(const Duration(seconds: 15));
    if (response.statusCode != 200) {
      throw LookupException('The cover could not be loaded (${response.statusCode}).');
    }
    return response.bodyBytes;
  }

  Future<Album> _apple(String id, String store, {required String kind}) async {
    final Uri uri = Uri.https('itunes.apple.com', '/lookup', <String, String>{
      'id': id,
      'entity': 'song',
      'limit': '200',
      'country': store,
    });
    final Album found = parseAppleLookup(await _fetch(uri));
    return found.copyWith(link: 'https://music.apple.com/$store/$kind/$id', kind: kind);
  }

  Future<Album> _deezer(String kind, String id) async {
    final String body = await _fetch(Uri.https('api.deezer.com', '/$kind/$id'));
    final Album album = parseDeezer(body, kind);
    // The songs of a long playlist come in parts.
    final Object? decoded = jsonDecode(body);
    final int total = decoded is Map<String, Object?> ? _whole(decoded['nb_tracks']) : 0;
    final List<Track> tracks = <Track>[...album.tracks];
    while (tracks.length < total) {
      final List<Track> more = parseDeezerTracks(await _fetch(Uri.https(
        'api.deezer.com',
        '/$kind/$id/tracks',
        <String, String>{'index': '${tracks.length}', 'limit': '100'},
      )));
      if (more.isEmpty) {
        break; // the rest cannot be played, and is not listed
      }
      tracks.addAll(more);
    }
    return album.copyWith(tracks: tracks);
  }

  /// Adds how much each song is played, for an album with too many songs to print: the card
  /// then names the best known ones. Only Deezer tells this without an account.
  Future<Album> _ranked(Album album) async {
    if (album.tracks.length <= CardLayout.maxTracks) {
      return album;
    }
    try {
      final List<Track> known = parseDeezerTracks(await _fetch(Uri.https('api.deezer.com', '/search/track', <String, String>{
        'q': 'artist:"${_words(album.artist)}" album:"${_words(album.title)}"',
        'order': 'RANKING',
        'limit': '100',
      })));
      final Map<String, int> ranks = <String, int>{};
      for (final Track t in known) {
        final String name = _plain(t.title);
        if (t.rank > (ranks[name] ?? 0)) {
          ranks[name] = t.rank;
        }
      }
      return album.copyWith(tracks: <Track>[
        for (final Track t in album.tracks)
          Track(title: t.title, seconds: t.seconds, artist: t.artist, rank: ranks[_plain(t.title)] ?? 0),
      ]);
    } catch (_) {
      return album; // then the card names the first songs
    }
  }

  /// A Spotify or Tidal link: the name and cover from Spotify's public card, the songs from
  /// MusicBrainz, and Apple's larger cover when the same album is there.
  Future<Album> _elsewhere(Album album, ShareLink link) async {
    Album found = album;
    if (link.service == MusicService.spotify) {
      try {
        final Object? card = jsonDecode(await _get(Uri.https(
          'open.spotify.com',
          '/oembed',
          <String, String>{'url': 'https://open.spotify.com/${link.kind}/${link.id}'},
        )));
        if (card is Map<String, Object?>) {
          found = found.copyWith(
            title: _text(card['title']),
            // The same picture at 640 px in place of 300.
            coverUrl: _text(card['thumbnail_url']).replaceFirst('ab67616d00001e02', 'ab67616d0000b273'),
          );
        }
      } catch (_) {
        // MusicBrainz may still know it.
      }
    }
    if (link.kind != 'album') {
      return found;
    }
    try {
      found = await _brainzAlbum(found, link);
    } catch (_) {
      return found;
    }
    try {
      final List<Found> same = await search('${found.artist} ${found.title}', service: MusicService.appleMusic);
      for (final Found f in same) {
        if (_plain(f.title) == _plain(found.title) && f.count == found.tracks.length) {
          final Album apple = await _apple(f.id, country, kind: f.kind);
          return apple.coverUrl.isEmpty ? found : found.copyWith(coverUrl: apple.coverUrl);
        }
      }
    } catch (_) {
      // Keep the cover there is.
    }
    return found;
  }

  Future<Album> _brainzAlbum(Album album, ShareLink link) async {
    final String address = link.service == MusicService.tidal
        ? 'https://tidal.com/album/${link.id}'
        : 'https://open.spotify.com/album/${link.id}';
    final Object? page = jsonDecode(await _brainz('url', <String, String>{'resource': address, 'inc': 'release-rels'}));
    String id = '';
    for (final Map<String, Object?> relation in _maps(page, 'relations')) {
      final Object? release = relation['release'];
      if (release is Map<String, Object?>) {
        id = _text(release['id']);
        break;
      }
    }
    if (id.isEmpty) {
      throw const LookupException('MusicBrainz does not know that link.');
    }
    await Future<void>.delayed(pause);
    final Object? release =
        jsonDecode(await _brainz('release/$id', <String, String>{'inc': 'artist-credits recordings'}));
    final StringBuffer artist = StringBuffer();
    for (final Map<String, Object?> credit in _maps(release, 'artist-credit')) {
      artist
        ..write(_text(credit['name']))
        ..write(_text(credit['joinphrase']));
    }
    final List<Track> tracks = <Track>[
      for (final Map<String, Object?> disc in _maps(release, 'media'))
        for (final Map<String, Object?> song in _maps(disc, 'tracks'))
          Track(title: _text(song['title']), seconds: (_whole(song['length']) / 1000).round()),
    ];
    if (tracks.isEmpty) {
      throw const LookupException('MusicBrainz has no songs for it.');
    }
    return album.copyWith(
      title: album.title.isEmpty && release is Map<String, Object?> ? _text(release['title']) : null,
      artist: artist.toString(),
      tracks: tracks,
    );
  }

  Future<String> _brainz(String path, Map<String, String> query) {
    return _get(Uri.https('musicbrainz.org', '/ws/2/$path', <String, String>{...query, 'fmt': 'json'}));
  }

  Future<String> _get(Uri uri) async {
    // MusicBrainz wants to know who asks. A browser sends its own name and allows no other.
    final Map<String, String>? headers =
        kIsWeb ? null : <String, String>{'User-Agent': 'TapDeck/0.2 (https://github.com/juano2310/tap_deck)'};
    final http.Response response = await _client.get(uri, headers: headers).timeout(const Duration(seconds: 12));
    if (response.statusCode != 200) {
      throw LookupException('${uri.host} answered ${response.statusCode}.');
    }
    return utf8.decode(response.bodyBytes);
  }
}

// ---- reading the replies

String _text(Object? value) => value == null ? '' : value.toString();

int _whole(Object? value) => value is num ? value.round() : 0;

/// The objects in the list [key] of [from], none when it is not there.
Iterable<Map<String, Object?>> _maps(Object? from, String key) {
  final Object? list = from is Map<String, Object?> ? from[key] : null;
  return list is List<Object?> ? list.whereType<Map<String, Object?>>() : const <Map<String, Object?>>[];
}

String _name(Object? from) => from is Map<String, Object?> ? _text(from['name']) : '';

/// A title without what stands in brackets and without " - EP" or " - Single".
String _bare(String title) {
  final String bare = title
      .replaceAll(RegExp(r'\s*[(\[][^)\]]*[)\]]'), '')
      .replaceFirst(RegExp(r'\s+-\s+(EP|Single)$', caseSensitive: false), '')
      .trim();
  return bare.isEmpty ? title : bare;
}

/// A title to compare: letters and digits only.
String _plain(String title) =>
    _bare(title).toLowerCase().replaceAll(RegExp(r'[^\p{L}\p{N}]+', unicode: true), '');

/// A title to put between quotes in a MusicBrainz question.
String _words(String title) => _bare(title).replaceAll(RegExp(r'["\\]'), ' ').trim();

/// The words in [text], in lower case.
List<String> _wordsIn(String text) => _unaccented(text.toLowerCase())
    .replaceAll(RegExp("['\u2019]"), '')
    .split(RegExp(r'[^\p{L}\p{N}]+', unicode: true))
    .where((String w) => w.isNotEmpty)
    .toList();

/// "beyonce" is what people type for "Beyoncé".
String _unaccented(String text) {
  const Map<String, String> plain = <String, String>{
    'a': 'àáâãäå',
    'c': 'ç',
    'e': 'èéêë',
    'i': 'ìíîï',
    'n': 'ñ',
    'o': 'òóôõöø',
    'u': 'ùúûü',
    'y': 'ýÿ',
  };
  String out = text;
  plain.forEach((String letter, String accented) {
    out = out.replaceAll(RegExp('[$accented]'), letter);
  });
  return out;
}

/// The name of an album without what stands in brackets: "(Remastered)", "[Deluxe Edition]".
List<String> _nameOf(Found f) => _wordsIn(f.title.replaceAll(RegExp(r'[(\[][^)\]]*[)\]]'), ' '));

/// The same for every edition of one album.
String _edition(Found f) => '${_nameOf(f).join(' ')}/${_wordsIn(f.artist).join(' ')}';

/// How many of the words that were asked for are in neither the title nor the artist.
int _missing(Set<String> asked, Found f) {
  final Set<String> all = <String>{..._wordsIn(f.title), ..._wordsIn(f.artist)};
  return asked.where((String w) => !_small.contains(w) && !all.contains(w)).length;
}

/// The numbers of the artists called [artist] in a search reply of Apple.
Iterable<String> _artistIds(String? body, String artist) {
  final String name = _wordsIn(artist).join(' ');
  return _maps(jsonDecode(body ?? '{}'), 'results')
      .where((Map<String, Object?> i) => i['artistId'] != null && _wordsIn(_text(i['artistName'])).join(' ') == name)
      .map((Map<String, Object?> i) => _text(i['artistId']));
}

/// Words that do not tell one album from another.
const Set<String> _small = <String>{'the', 'a', 'an', 'and'};

typedef _Ranked = ({Found found, List<int> key});

/// Puts the albums that were asked for first, and gives back the [most] best of them.
///
/// A catalogue answers with everything the words appear in, in an order of its own: every
/// edition, tributes, karaoke versions, albums that only have a song of that name. Here an
/// albums that have all the words in their name or artist come first, the most played on
/// top. [popularity] tells how much each is played (see [parsePopularity]).
///
/// Where that is not known, an album comes first when the words name it and its artist,
/// then those with less in the name that was not asked for, then those that come first in
/// [known]. Of the editions of one album the one with the fewest songs comes first: that is
/// the plain one.
List<Found> rankFound(
  String asked,
  List<Found> found, {
  List<Found> known = const <Found>[],
  Map<String, int> popularity = const <String, int>{},
  int most = 30,
}) {
  final Map<String, int> fame = <String, int>{};
  for (int i = 0; i < known.length; i++) {
    fame.putIfAbsent(_edition(known[i]), () => i);
  }
  final Set<String> words = _wordsIn(asked).toSet();
  final Map<String, int> firstOf = <String, int>{}; // where the first edition of an album stands
  final Set<String> seen = <String>{};
  final List<_Ranked> ranked = <_Ranked>[];
  for (int at = 0; at < found.length; at++) {
    final Found f = found[at];
    final List<String> artist = _wordsIn(f.artist);
    final List<String> title = _wordsIn(f.title);
    final List<String> name = _nameOf(f);
    // Apple lists some editions twice, explicit and clean. Once is enough.
    if (!seen.add('${title.join(' ')}/${artist.join(' ')}/${f.count}')) {
      continue;
    }
    final int first = firstOf.putIfAbsent(_edition(f), () => at);
    final int missing = _missing(words, f);
    final List<String> who = artist.where((String w) => !_small.contains(w)).toList();
    final int byArtist = who.isNotEmpty && who.every(words.contains) ? 0 : (who.any(words.contains) ? 1 : 2);
    // Only the artist was named: then every album is as good, and singles go last.
    final bool onlyArtist = byArtist == 0 && words.every(artist.contains);
    final int extra = onlyArtist
        ? (f.title.endsWith('- Single') ? 1 : 0)
        : name.where((String w) => !_small.contains(w) && !words.contains(w)).length;
    ranked.add((
      found: f,
      key: <int>[
        missing,
        -(popularity[_edition(f)] ?? 0),
        byArtist,
        extra,
        fame[_edition(f)] ?? known.length,
        first,
        f.count > 0 ? f.count : 1 << 20,
        at,
      ],
    ));
  }
  ranked.sort((_Ranked a, _Ranked b) {
    for (int i = 0; i < a.key.length; i++) {
      final int order = a.key[i].compareTo(b.key[i]);
      if (order != 0) {
        return order;
      }
    }
    return 0;
  });
  return <Found>[for (final _Ranked r in ranked.take(most)) r.found];
}

/// Reads from a list of songs of Deezer how much their albums are played: an album counts
/// as much as its most played song. The same for every edition of an album.
Map<String, int> parsePopularity(String body) {
  final Map<String, int> ranks = <String, int>{};
  for (final Map<String, Object?> song in _maps(jsonDecode(body), 'data')) {
    final Object? album = song['album'];
    final String title = album is Map<String, Object?> ? _text(album['title']) : '';
    if (title.isEmpty) {
      continue;
    }
    final String name = _edition(
      Found(source: MusicService.deezer, kind: 'album', id: '', title: title, artist: _name(song['artist'])),
    );
    final int rank = _whole(song['rank']);
    if (rank > (ranks[name] ?? 0)) {
      ranks[name] = rank;
    }
  }
  return ranks;
}

/// Reads Apple's search reply: albums, or songs, which each name the album they are on.
List<Found> parseAppleSearch(String body) {
  return <Found>[
    for (final Map<String, Object?> item in _maps(jsonDecode(body), 'results'))
      if (item['collectionId'] != null && _text(item['collectionName']).isNotEmpty)
        Found(
          source: MusicService.appleMusic,
          kind: 'album',
          id: _text(item['collectionId']),
          title: _text(item['collectionName']),
          artist: _text(item['collectionArtistName'] ?? item['artistName']),
          coverUrl: _text(item['artworkUrl100']).replaceFirst('100x100bb', '200x200bb'),
          year: _text(item['releaseDate']).split('-').first,
          // A song only tells how many there are on its own disc.
          count: _whole(item['discCount']) > 1 ? 0 : _whole(item['trackCount']),
        ),
  ];
}

/// Reads Deezer's search reply, for albums or playlists.
List<Found> parseDeezerSearch(String body, String kind) {
  final Object? decoded = jsonDecode(body);
  _deezerError(decoded);
  final bool list = kind == 'playlist';
  return <Found>[
    for (final Map<String, Object?> item in _maps(decoded, 'data'))
      if (item['id'] != null)
        Found(
          source: MusicService.deezer,
          kind: kind,
          id: _text(item['id']),
          title: _text(item['title']),
          artist: _name(item[list ? 'user' : 'artist']),
          coverUrl: _text(item[list ? 'picture_medium' : 'cover_medium']),
          count: _whole(item['nb_tracks']),
        ),
  ];
}

/// Reads Deezer's reply about one album, playlist or track.
Album parseDeezer(String body, String kind) {
  final Object? decoded = jsonDecode(body);
  _deezerError(decoded);
  if (decoded is! Map<String, Object?>) {
    throw const LookupException('Deezer sent something unexpected.');
  }
  final Object? on = decoded['album'];
  final String cover = switch (kind) {
    'playlist' => _text(decoded['picture_xl']),
    'track' => on is Map<String, Object?> ? _text(on['cover_xl']) : '',
    _ => _text(decoded['cover_xl']),
  };
  return Album(
    link: 'https://www.deezer.com/$kind/${_text(decoded['id'])}',
    service: MusicService.deezer,
    kind: kind,
    title: _text(decoded['title']),
    artist: _name(decoded[kind == 'playlist' ? 'creator' : 'artist']),
    coverUrl: cover,
    tracks: kind == 'track'
        ? <Track>[Track(title: _text(decoded['title']), seconds: _whole(decoded['duration']))]
        : <Track>[
            for (final Map<String, Object?> song in _maps(decoded['tracks'], 'data'))
              _deezerTrack(song),
          ],
  );
}

/// Reads a list of songs from Deezer: a part of a playlist, or a search.
List<Track> parseDeezerTracks(String body) {
  final Object? decoded = jsonDecode(body);
  _deezerError(decoded);
  return _maps(decoded, 'data').map(_deezerTrack).toList();
}

Track _deezerTrack(Map<String, Object?> song) => Track(
      title: _text(song['title']),
      seconds: _whole(song['duration']),
      artist: _name(song['artist']),
      rank: _whole(song['rank']),
    );

/// Deezer answers 200 also when something is wrong, and says what in the reply.
void _deezerError(Object? decoded) {
  if (decoded is Map<String, Object?> && decoded['error'] is Map<String, Object?>) {
    throw const LookupException('Deezer did not answer that. Try again in a moment.');
  }
}

typedef _Song = ({int disc, int number, Track track});

/// Reads Apple's lookup reply: the first result is the album, the rest are its songs. For
/// a link to one song the song is all there is, and gives its name to the card.
Album parseAppleLookup(String body) {
  String title = '';
  String artist = '';
  String art = '';
  String songArtist = '';
  String songArt = '';
  final List<_Song> songs = <_Song>[];
  for (final Map<String, Object?> item in _maps(jsonDecode(body), 'results')) {
    if (item['wrapperType'] == 'collection') {
      title = _text(item['collectionName']);
      artist = _text(item['artistName']);
      art = _text(item['artworkUrl100']);
    } else if (item['wrapperType'] == 'track' && item['kind'] == 'song') {
      songArtist = _text(item['artistName']);
      songArt = _text(item['artworkUrl100']);
      songs.add((
        disc: (item['discNumber'] as num?)?.toInt() ?? 1,
        number: (item['trackNumber'] as num?)?.toInt() ?? songs.length + 1,
        track: Track(
          title: _text(item['trackName']),
          seconds: (_whole(item['trackTimeMillis']) / 1000).round(),
          artist: _text(item['artistName']),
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
  if (title.isEmpty && songs.length == 1) {
    title = songs.first.track.title;
    artist = songArtist;
    art = songArt;
  }
  return Album(
    link: '',
    service: MusicService.appleMusic,
    kind: 'album',
    title: title,
    artist: artist,
    coverUrl: art.replaceFirst('100x100bb', '1200x1200bb'),
    tracks: songs.map((_Song s) => s.track).toList(),
  );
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

/// Typed text has only names and lengths. This gives the songs of [typed] that were there
/// [before] their artist and rank back.
List<Track> keepDetails(List<Track> typed, List<Track> before) {
  final Map<String, Track> known = <String, Track>{};
  for (final Track t in before) {
    known.putIfAbsent(t.title, () => t);
  }
  return <Track>[
    for (final Track t in typed)
      Track(title: t.title, seconds: t.seconds, artist: known[t.title]?.artist ?? '', rank: known[t.title]?.rank ?? 0),
  ];
}

String trackText(List<Track> tracks) {
  return tracks.map((Track t) => t.seconds > 0 ? '${t.title} ${formatDuration(t.seconds)}' : t.title).join('\n');
}
