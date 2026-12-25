import 'dart:convert';

import 'package:flutter_test/flutter_test.dart';
import 'package:tap_deck/model/album.dart';
import 'package:tap_deck/services/album_lookup.dart';

void main() {
  test('Apple lookup reply becomes an album with its songs in order', () {
    final String body = jsonEncode(<String, Object?>{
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
    final Album album = parseAppleLookup(body);
    expect(album.title, 'Paper Rivers');
    expect(album.artist, 'Low Tide Motel');
    expect(album.coverUrl, 'https://example.com/art/1200x1200bb.jpg');
    expect(album.tracks.map((Track t) => t.title).toList(), <String>['Glass Harbor', 'Paper Rivers']);
    expect(album.tracks.first.seconds, 221);
    expect(album.totalSeconds, 419);
  });

  test('song.link reply gives the name and the Apple album number', () {
    final String body = jsonEncode(<String, Object?>{
      'entityUniqueId': 'SPOTIFY_ALBUM::abc',
      'entitiesByUniqueId': <String, Object?>{
        'SPOTIFY_ALBUM::abc': <String, Object?>{'id': 'abc', 'title': 'Paper Rivers', 'artistName': 'Low Tide Motel', 'thumbnailUrl': 'https://example.com/c.jpg'},
        'ITUNES_ALBUM::1234': <String, Object?>{'id': '1234', 'title': 'Paper Rivers'},
      },
    });
    final ({String title, String artist, String coverUrl, String? appleAlbumId}) found = describeSongLink(body);
    expect(found.title, 'Paper Rivers');
    expect(found.artist, 'Low Tide Motel');
    expect(found.appleAlbumId, '1234');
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
