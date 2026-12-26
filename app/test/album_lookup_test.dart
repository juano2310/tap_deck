import 'dart:convert';

import 'package:flutter_test/flutter_test.dart';
import 'package:http/http.dart' as http;
import 'package:http/testing.dart';
import 'package:tap_deck/model/album.dart';
import 'package:tap_deck/services/album_lookup.dart';

import 'scripted_lookup.dart';

void main() {
  test('Apple lookup reply becomes an album with its songs in order', () {
    final Album album = parseAppleLookup(appleAlbum);
    expect(album.title, 'Paper Rivers');
    expect(album.artist, 'Low Tide Motel');
    expect(album.coverUrl, 'https://example.com/art/1200x1200bb.jpg');
    expect(album.tracks.map((Track t) => t.title).toList(), <String>['Glass Harbor', 'Paper Rivers']);
    expect(album.tracks.first.seconds, 221);
    expect(album.totalSeconds, 419);
  });

  test('a link to one Apple song takes its name from the song', () {
    final Album album = parseAppleLookup(jsonEncode(<String, Object?>{
      'results': <Object?>[
        <String, Object?>{
          'wrapperType': 'track',
          'kind': 'song',
          'trackName': 'Salt Line',
          'artistName': 'Low Tide Motel',
          'artworkUrl100': 'https://example.com/art/100x100bb.jpg',
          'trackTimeMillis': 243000,
        },
      ],
    }));
    expect(album.title, 'Salt Line');
    expect(album.artist, 'Low Tide Motel');
    expect(album.coverUrl, contains('1200x1200bb'));
  });

  test('albums are searched in the catalogue of Apple, also for Spotify', () async {
    final List<Uri> asked = <Uri>[];
    final List<Found> found = await scripted(asked: asked).search('paper rivers', service: MusicService.spotify);
    expect(asked.first.host, 'itunes.apple.com');
    expect(asked.first.queryParameters['entity'], 'album');
    expect(found.single.title, 'Paper Rivers');
    expect(found.single.year, '2019');
    expect(found.single.count, 2);
  });

  test('an album found at Apple opens with a link the speakers can play', () async {
    final AlbumLookup lookup = scripted();
    final Found found = (await lookup.search('paper rivers', service: MusicService.appleMusic)).single;
    final Album album = await lookup.open(found);
    expect(album.link, 'https://music.apple.com/us/album/1234');
    expect(album.service, MusicService.appleMusic);
    expect(album.tracks.length, 2);
  });

  test('Deezer playlists are found and opened', () async {
    final AlbumLookup lookup = scripted();
    final Found found =
        (await lookup.search('ferry', service: MusicService.deezer, kind: 'playlist')).single;
    expect(found.artist, 'Harbor Master');
    expect(found.count, 3);
    final Album list = await lookup.open(found);
    expect(list.link, 'https://www.deezer.com/playlist/77');
    expect(list.kind, 'playlist');
    expect(list.title, 'Ferry songs');
    expect(list.artist, 'Harbor Master');
    expect(list.coverUrl, 'https://example.com/xl.jpg');
    // The third song comes from a second question.
    expect(list.tracks.map((Track t) => t.title), <String>['Night Ferry', 'Undertow', 'Slow Boat']);
    expect(list.tracks.last.seconds, 201);
    expect(list.tracks.last.artist, 'Low Tide Motel');
    expect(list.tracks.last.rank, 512000);
  });

  test('only Deezer is searched for playlists', () {
    expect(AlbumLookup.canSearch(MusicService.deezer, 'playlist'), isTrue);
    expect(AlbumLookup.canSearch(MusicService.spotify, 'playlist'), isFalse);
    expect(AlbumLookup.canSearch(MusicService.spotify, 'album'), isTrue);
    expect(
      AlbumLookup.searchPage(MusicService.spotify, 'playlist', 'late night').toString(),
      'https://open.spotify.com/search/late%20night/playlists',
    );
  });

  test('an error of Deezer is told', () {
    final String body = jsonEncode(<String, Object?>{
      'error': <String, Object?>{'type': 'Exception', 'message': 'Quota limit exceeded', 'code': 4},
    });
    expect(() => parseDeezerSearch(body, 'album'), throwsA(isA<LookupException>()));
  });

  test('MusicBrainz gives the Spotify link of the same edition only', () async {
    final AlbumLookup lookup = scripted();
    final Album album = parseAppleLookup(appleAlbum);
    expect(await lookup.linkFor(album, MusicService.spotify), 'https://open.spotify.com/album/two');
    expect(await lookup.linkFor(album, MusicService.tidal), isNull);
    final Album longer = album.copyWith(tracks: <Track>[...album.tracks, const Track(title: 'Bonus')]);
    expect(await lookup.linkFor(longer, MusicService.spotify), 'https://open.spotify.com/album/three');
    expect(await lookup.linkFor(album.copyWith(title: 'Night Ferry'), MusicService.spotify), isNull);
  });

  test('a Spotify link is read without an account', () async {
    final Album album = await scripted().find('https://open.spotify.com/album/two?si=x');
    expect(album.link, 'https://open.spotify.com/album/two?si=x');
    expect(album.service, MusicService.spotify);
    expect(album.title, 'Paper Rivers');
    expect(album.artist, 'Low Tide Motel');
    expect(album.tracks.map((Track t) => t.seconds).toList(), <int>[221, 198]);
    expect(album.coverUrl, 'https://example.com/art/1200x1200bb.jpg');
  });

  test('a link still makes a card when nothing answers', () async {
    final AlbumLookup lookup = AlbumLookup(
      client: MockClient((http.Request request) async => http.Response('', 500)),
      fetch: (Uri uri) async => throw StateError('offline'),
      pause: Duration.zero,
    );
    final Album album = await lookup.find('https://tidal.com/album/55');
    expect(album.service, MusicService.tidal);
    expect(album.title, '');
    expect(album.tracks, isEmpty);
    await expectLater(lookup.find('hello'), throwsA(isA<LookupException>()));
  });

  test('what was asked for comes first, and of its editions the plain one', () {
    Found found(String title, String artist, int count) => Found(
          source: MusicService.appleMusic,
          kind: 'album',
          id: '$title $count',
          title: title,
          artist: artist,
          count: count,
        );
    final List<Found> ranked = rankFound('nirvana nevermind', <Found>[
      found('Nevermind: A Tribute to Nirvana', 'Various Artists', 12),
      found('Nevermind (Super Deluxe Edition)', 'Nirvana', 70),
      found('Greatest Hits', 'Somebody Else', 10),
      found('Nevermind (Remastered)', 'Nirvana', 13),
      found('Nevermind (Remastered)', 'Nirvana', 13),
      found('Nirvana', 'Nirvana', 14),
    ]);
    expect(ranked.map((Found f) => '${f.title}, ${f.count}'), <String>[
      'Nevermind (Remastered), 13',
      'Nevermind (Super Deluxe Edition), 70',
      'Nevermind: A Tribute to Nirvana, 12',
      'Nirvana, 14',
      'Greatest Hits, 10',
    ]);

    // Only the artist was named: the catalogue's own order stays, tributes go last.
    final List<Found> byArtist = rankFound('nirvana', <Found>[
      found('MTV Unplugged in New York', 'Nirvana', 14),
      found('A Tribute to Nirvana', 'Various Artists', 10),
      found('Bleach', 'Nirvana', 13),
    ]);
    expect(byArtist.map((Found f) => f.title), <String>['MTV Unplugged in New York', 'Bleach', 'A Tribute to Nirvana']);

    expect(rankFound('x', List<Found>.generate(40, (int i) => found('Album $i', 'Artist', 10))).length, 30);
  });

  /// Apple as it really answers: its album search gives covers only. [songs]: whether its
  /// song search gives anything. Deezer knows the album.
  AlbumLookup nevermind({bool artists = true, bool deezer = true, bool songs = false}) {
    Map<String, Object?> album(int id, String title, String artist, int count) => <String, Object?>{
          'collectionId': id,
          'collectionName': title,
          'artistName': artist,
          'trackCount': count,
          'releaseDate': '1991-09-24T07:00:00Z',
        };
    return AlbumLookup(
      client: MockClient((http.Request request) async => http.Response('', 500)),
      fetch: (Uri uri) async {
        final Map<String, String> q = uri.queryParameters;
        List<Object?> results = <Object?>[];
        if (uri.host == 'api.deezer.com') {
          if (!deezer) {
            throw StateError('offline');
          }
          if (uri.path == '/search/track') {
            return jsonEncode(<String, Object?>{
              'data': <Object?>[
                for (final (String, int) a in <(String, int)>[
                  ('In Utero (20th Anniversary)', 700000),
                  ('Bleach', 800000),
                  ('Nevermind (Remastered)', 950000),
                  ('Nevermind (Remastered)', 600000),
                ])
                  <String, Object?>{
                    'title': 'A song',
                    'rank': a.$2,
                    'artist': <String, Object?>{'name': 'Nirvana'},
                    'album': <String, Object?>{'title': a.$1},
                  },
              ],
            });
          }
          if (uri.path == '/album/5') {
            return jsonEncode(<String, Object?>{'upc': '720642442524'});
          }
          return jsonEncode(<String, Object?>{
            'data': <Object?>[
              for (final (int, String) a in <(int, String)>[(5, 'Nevermind (Remastered)'), (6, 'In Utero')])
                <String, Object?>{'id': a.$1, 'title': a.$2, 'nb_tracks': 13, 'artist': <String, Object?>{'name': 'Nirvana'}},
            ],
          });
        }
        if (q['entity'] == 'musicArtist' && artists) {
          results = <Object?>[
            <String, Object?>{'artistId': 1, 'artistName': 'Nirvana'},
            <String, Object?>{'artistId': 2, 'artistName': 'Nirvana Tribute Band'},
          ];
        } else if (q['entity'] == 'song' && songs) {
          results = <Object?>[
            <String, Object?>{...album(100, 'Nevermind', 'Nirvana', 12), 'trackName': 'Breed', 'artistId': 1},
          ];
        } else if (uri.path == '/lookup' && (q['id'] == '1' || q['upc'] != null)) {
          results = <Object?>[
            <String, Object?>{'wrapperType': 'artist', 'artistName': 'Nirvana', 'artistId': 1},
            album(101, 'Bleach', 'Nirvana', 11),
            album(102, 'In Utero', 'Nirvana', 12),
            album(103, 'Breed - Single', 'Nirvana', 1),
            album(104, 'Nevermind (Super Deluxe Edition)', 'Nirvana', 70),
            album(100, 'Nevermind', 'Nirvana', 12),
          ];
        } else if (q['entity'] == 'album' && uri.path == '/search') {
          results = <Object?>[
            album(200, 'Nirvana Nevermind: Solo Violin', 'Dr. Sick', 13),
            album(201, 'Nevermind, Not Nirvana - Single', 'Brett Newski', 1),
          ];
        }
        return jsonEncode(<String, Object?>{'results': results});
      },
    );
  }

  test('an album that the album search of Apple leaves out is found', () async {
    for (final AlbumLookup lookup in <AlbumLookup>[
      nevermind(), // among the albums of the artist
      nevermind(artists: false), // by its barcode
      nevermind(deezer: false, songs: true), // through its songs
    ]) {
      for (final MusicService service in <MusicService>[MusicService.appleMusic, MusicService.spotify]) {
        final List<Found> found = await lookup.search('nirvana nevermind', service: service);
        expect(found.first.id, '100');
        expect(found.first.artist, 'Nirvana');
      }
    }
    // By its name alone, too.
    expect((await nevermind().search('nevermind', service: MusicService.appleMusic)).first.id, '100');
  });

  test('the name of an artist gives the albums, the most played first', () async {
    final List<Found> found = await nevermind().search('Nirvana', service: MusicService.appleMusic);
    expect(found.take(5).map((Found f) => f.title), <String>[
      'Nevermind',
      'Nevermind (Super Deluxe Edition)',
      'Bleach',
      'In Utero',
      'Breed - Single',
    ]);
  });

  test('of the albums that match, the most played comes first', () {
    Found by(String title, String artist) =>
        Found(source: MusicService.appleMusic, kind: 'album', id: title, title: title, artist: artist);
    final Map<String, int> popularity = parsePopularity(jsonEncode(<String, Object?>{
      'data': <Object?>[
        <String, Object?>{
          'rank': 900000,
          'artist': <String, Object?>{'name': 'Second'},
          'album': <String, Object?>{'title': 'Rivers of Paper (Deluxe)'},
        },
        <String, Object?>{
          'rank': 990000,
          'artist': <String, Object?>{'name': 'Third'},
          'album': <String, Object?>{'title': 'Something else'},
        },
      ],
    }));
    final List<Found> found = rankFound(
      'paper rivers',
      <Found>[by('Something else', 'Third'), by('Paper Rivers', 'First'), by('Rivers of Paper', 'Second')],
      popularity: popularity,
    );
    // Popular alone is not enough: the words have to be there.
    expect(found.map((Found f) => f.artist), <String>['Second', 'First', 'Third']);
  });

  test('accents and apostrophes need not be typed', () {
    Found by(String title, String artist) =>
        Found(source: MusicService.appleMusic, kind: 'album', id: title, title: title, artist: artist);
    final List<Found> found = rankFound('beyonce dont', <Found>[by('Other', 'Beyonce'), by("Don't", 'Beyoncé')]);
    expect(found.first.title, "Don't");
  });

  test('the Apple store follows the country of the phone, when it is one', () {
    expect(AlbumLookup.store('AR'), 'ar');
    expect(AlbumLookup.store('419'), 'us');
    expect(AlbumLookup.store(null), 'us');
  });

  test('typed track lists', () {
    final List<Track> tracks = parseTrackText('1. Glass Harbor 3:41\n\nPaper Rivers\n03 Salt Line 4:03');
    expect(tracks.length, 3);
    expect(tracks[0].title, 'Glass Harbor');
    expect(tracks[0].seconds, 221);
    expect(tracks[1].seconds, 0);
    expect(tracks[2].title, 'Salt Line');
    expect(trackText(tracks), 'Glass Harbor 3:41\nPaper Rivers\nSalt Line 4:03');
  });
}
