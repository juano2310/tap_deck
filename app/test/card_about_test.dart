import 'package:flutter_test/flutter_test.dart';
import 'package:tap_deck/card/card_about.dart';
import 'package:tap_deck/card/card_layout.dart';
import 'package:tap_deck/model/album.dart';
import 'package:tap_deck/services/album_lookup.dart';

import 'scripted_lookup.dart';

void main() {
  Album list(List<Track> tracks, {String kind = 'playlist', String artist = 'Harbor Master'}) => Album(
        link: 'https://www.deezer.com/playlist/77',
        service: MusicService.deezer,
        kind: kind,
        title: 'Ferry songs',
        artist: artist,
        tracks: tracks,
      );

  /// [count] songs of 200 seconds, the later the more played, by three artists in turn.
  List<Track> songs(int count) => List<Track>.generate(
        count,
        (int i) => Track(title: 'Song ${i + 1}', seconds: 200, artist: 'Artist ${'ABC'[i % 3]}', rank: i + 1),
      );

  test('a list that can be read is printed, a longer one is described', () {
    expect(isDescribed(list(songs(CardLayout.maxTracks), kind: 'album')), isFalse);
    expect(isDescribed(list(songs(CardLayout.maxTracks + 1), kind: 'album')), isTrue);
    expect(isDescribed(list(songs(CardLayout.twoColumnsAbove))), isFalse);
    expect(isDescribed(list(songs(CardLayout.twoColumnsAbove + 1))), isTrue);
    expect(isDescribed(list(songs(3)).copyWith(about: 'For the ferry.')), isTrue);
  });

  test('the description says whose it is, how much there is and who is on it', () {
    expect(
      describe(list(songs(100))),
      'A playlist by Harbor Master with 100 songs from 3 artists, 5 h 33 min of music. '
      'Heard most: Artist A, Artist B and Artist C.',
    );
    expect(
      describe(list(const <Track>[Track(title: 'Undertow')], kind: 'album', artist: '')),
      'An album with 1 song.',
    );
    expect(describe(list(const <Track>[])), '');
    expect(describe(list(songs(100)).copyWith(about: 'For the ferry.')), 'For the ferry.');
  });

  test('the most played songs come first, each once', () {
    expect(highlights(list(songs(50)), 3).map((Track t) => t.title), <String>['Song 50', 'Song 49', 'Song 48']);
    final List<Track> twice = highlights(
      list(const <Track>[
        Track(title: 'Undertow', rank: 5),
        Track(title: 'Undertow (Live)', rank: 9),
        Track(title: 'Low Tide', rank: 1),
      ]),
      5,
    );
    expect(twice.map((Track t) => t.title), <String>['Undertow (Live)', 'Low Tide']);
    // Nothing known: the order of the list.
    expect(
      highlights(list(const <Track>[Track(title: 'B'), Track(title: 'A')]), 1).single.title,
      'B',
    );
  });

  test('who plays a song and how often it is played survive saving and editing', () {
    final Album album = list(songs(3)).copyWith(about: 'For the ferry.');
    final Album saved = Album.fromJson(album.toJson());
    expect(saved.about, 'For the ferry.');
    expect(saved.tracks.last.artist, 'Artist C');
    expect(saved.tracks.last.rank, 3);

    final List<Track> edited = keepDetails(parseTrackText('Song 3 3:20\nSomething new'), album.tracks);
    expect(edited.first.artist, 'Artist C');
    expect(edited.first.rank, 3);
    expect(edited.last.title, 'Something new');
    expect(edited.last.rank, 0);
  });

  test('a long album learns from Deezer which songs are played most', () async {
    final Album album = await scripted(songs: 45).open(const Found(
      source: MusicService.appleMusic,
      kind: 'album',
      id: '1234',
      title: 'Paper Rivers',
      artist: 'Low Tide Motel',
    ));
    expect(album.tracks.length, 45);
    expect(highlights(album, 2).map((Track t) => t.title), <String>['Song 30', 'Song 7']);
  });
}
