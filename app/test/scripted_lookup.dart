import 'dart:convert';

import 'package:http/http.dart' as http;
import 'package:http/testing.dart';
import 'package:tap_deck/services/album_lookup.dart';

/// Replies in the shape the catalogues send, for one invented album and one playlist.
final String appleAlbum = jsonEncode(<String, Object?>{
  'resultCount': 3,
  'results': <Object?>[
    <String, Object?>{
      'wrapperType': 'collection',
      'collectionName': 'Paper Rivers',
      'artistName': 'Low Tide Motel',
      'artworkUrl100': 'https://example.com/art/100x100bb.jpg',
    },
    <String, Object?>{'wrapperType': 'track', 'kind': 'song', 'trackName': 'Paper Rivers', 'trackNumber': 2, 'discNumber': 1, 'trackTimeMillis': 198000},
    <String, Object?>{'wrapperType': 'track', 'kind': 'song', 'trackName': 'Glass Harbor', 'trackNumber': 1, 'discNumber': 1, 'trackTimeMillis': 221400},
  ],
});

/// The search list has no covers, so that no test waits for a picture.
final String _appleSearch = jsonEncode(<String, Object?>{
  'resultCount': 1,
  'results': <Object?>[
    <String, Object?>{
      'wrapperType': 'collection',
      'collectionId': 1234,
      'collectionName': 'Paper Rivers',
      'artistName': 'Low Tide Motel',
      'trackCount': 2,
      'releaseDate': '2019-05-03T07:00:00Z',
    },
  ],
});

final String _deezerSearch = jsonEncode(<String, Object?>{
  'data': <Object?>[
    <String, Object?>{
      'id': 77,
      'title': 'Ferry songs',
      'nb_tracks': 3,
      'user': <String, Object?>{'name': 'Harbor Master'},
    },
  ],
});

final String _deezerPlaylist = jsonEncode(<String, Object?>{
  'id': 77,
  'title': 'Ferry songs',
  'picture_xl': 'https://example.com/xl.jpg',
  'nb_tracks': 3,
  'creator': <String, Object?>{'name': 'Harbor Master'},
  'tracks': <String, Object?>{
    'data': <Object?>[
      <String, Object?>{'title': 'Night Ferry', 'duration': 236},
      <String, Object?>{'title': 'Undertow', 'duration': 264},
    ],
  },
});

/// The rest of the playlist, asked for on its own.
final String _deezerPart = jsonEncode(<String, Object?>{
  'data': <Object?>[
    <String, Object?>{
      'title': 'Slow Boat',
      'duration': 201,
      'rank': 512000,
      'artist': <String, Object?>{'name': 'Low Tide Motel'},
    },
  ],
});

/// Which songs of the long album are played most.
final String _deezerRanks = jsonEncode(<String, Object?>{
  'data': <Object?>[
    <String, Object?>{'title': 'Song 30 (Remastered)', 'rank': 900000},
    <String, Object?>{'title': 'Song 7', 'rank': 800000},
  ],
});

/// Apple's reply for an album of [count] songs.
String _longAlbum(int count) => jsonEncode(<String, Object?>{
      'results': <Object?>[
        <String, Object?>{'wrapperType': 'collection', 'collectionName': 'Paper Rivers', 'artistName': 'Low Tide Motel'},
        for (int i = 1; i <= count; i++)
          <String, Object?>{'wrapperType': 'track', 'kind': 'song', 'trackName': 'Song $i', 'trackNumber': i, 'trackTimeMillis': 200000},
      ],
    });

/// What MusicBrainz knows of "Paper Rivers": three releases, how many songs each has and
/// where each can be heard.
const Map<String, int> _songsOn = <String, int>{'three': 3, 'nine': 2, 'two': 2};
const Map<String, String> _heardAt = <String, String>{
  'three': 'https://open.spotify.com/album/three',
  'nine': 'https://www.deezer.com/album/9',
  'two': 'https://open.spotify.com/album/two',
};

/// A lookup whose network is the replies above. [musicBrainz] false: it knows nothing.
/// [songs]: the album has that many.
AlbumLookup scripted({List<Uri>? asked, bool musicBrainz = true, int? songs}) {
  return AlbumLookup(
    pause: Duration.zero,
    fetch: (Uri uri) async {
      asked?.add(uri);
      if (uri.host == 'api.deezer.com') {
        if (uri.path == '/search/track') {
          return _deezerRanks;
        }
        if (uri.path.endsWith('/tracks')) {
          return _deezerPart;
        }
        return uri.path.startsWith('/search/') ? _deezerSearch : _deezerPlaylist;
      }
      if (uri.path == '/search') {
        return _appleSearch;
      }
      return songs == null ? appleAlbum : _longAlbum(songs);
    },
    client: MockClient((http.Request request) async {
      final Uri uri = request.url;
      Object? reply;
      if (uri.host == 'open.spotify.com') {
        reply = <String, Object?>{'title': 'Paper Rivers', 'thumbnail_url': 'https://example.com/ab67616d00001e02'};
      } else if (uri.host == 'musicbrainz.org' && musicBrainz) {
        if (uri.path == '/ws/2/release') {
          // A search: the releases of that name with that many songs.
          final String query = uri.queryParameters['query'] ?? '';
          reply = <String, Object?>{
            'releases': <Object?>[
              for (final MapEntry<String, int> release in _songsOn.entries)
                if (query.contains('release:"Paper Rivers"') && query.contains('tracks:${release.value}'))
                  <String, Object?>{'id': release.key, 'title': 'Paper Rivers', 'track-count': release.value},
            ],
          };
        } else if (_heardAt.containsKey(uri.pathSegments.last)) {
          reply = <String, Object?>{
            'relations': <Object?>[
              <String, Object?>{
                'type': 'streaming',
                'url': <String, Object?>{'resource': _heardAt[uri.pathSegments.last]},
              },
            ],
          };
        } else if (uri.path == '/ws/2/url') {
          reply = <String, Object?>{
            'relations': <Object?>[
              <String, Object?>{
                'release': <String, Object?>{'id': 'r'},
              },
            ],
          };
        } else if (uri.path == '/ws/2/release/r') {
          reply = <String, Object?>{
            'title': 'Paper Rivers',
            'artist-credit': <Object?>[
              <String, Object?>{'name': 'Low Tide Motel', 'joinphrase': ''},
            ],
            'media': <Object?>[
              <String, Object?>{
                'tracks': <Object?>[
                  <String, Object?>{'title': 'Glass Harbor', 'length': 221000},
                  <String, Object?>{'title': 'Paper Rivers', 'length': 198000},
                ],
              },
            ],
          };
        }
      }
      return reply == null ? http.Response('{}', 404) : http.Response(jsonEncode(reply), 200);
    }),
  );
}
