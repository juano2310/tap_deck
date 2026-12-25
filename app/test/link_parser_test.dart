import 'package:flutter_test/flutter_test.dart';
import 'package:tap_deck/model/album.dart';
import 'package:tap_deck/services/link_parser.dart';

void main() {
  test('Spotify album links, with and without tracking text', () {
    for (final String link in <String>[
      'https://open.spotify.com/album/6wiUBliPe76YAVpNEdidpY?si=abcDEF123',
      'https://open.spotify.com/intl-de/album/6wiUBliPe76YAVpNEdidpY',
      'spotify:album:6wiUBliPe76YAVpNEdidpY',
    ]) {
      final ShareLink? parsed = parseShareLink(link);
      expect(parsed, isNotNull, reason: link);
      expect(parsed!.service, MusicService.spotify);
      expect(parsed.kind, 'album');
      expect(parsed.id, '6wiUBliPe76YAVpNEdidpY');
    }
  });

  test('Apple Music album, song and playlist links', () {
    final ShareLink album = parseShareLink('https://music.apple.com/dk/album/amused-to-death/975952384')!;
    expect(album.service, MusicService.appleMusic);
    expect(album.kind, 'album');
    expect(album.id, '975952384');
    expect(album.country, 'dk');

    expect(parseShareLink('https://music.apple.com/us/album/1440857781')!.id, '1440857781');

    final ShareLink song = parseShareLink('https://music.apple.com/us/album/black-velvet/217502930?i=217503142')!;
    expect(song.kind, 'song');
    expect(song.id, '217503142');

    final ShareLink list = parseShareLink(
      'https://music.apple.com/dk/playlist/power-ballads-essentials/pl.92e04ee75ed64804b9df468b5f45a161',
    )!;
    expect(list.kind, 'playlist');
    expect(list.id, 'pl.92e04ee75ed64804b9df468b5f45a161');
  });

  test('other text is not a link', () {
    expect(parseShareLink('https://example.com/album/1'), isNull);
    expect(parseShareLink('hello'), isNull);
  });
}
