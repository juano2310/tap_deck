import 'dart:typed_data';

import 'package:flutter_test/flutter_test.dart';
import 'package:tap_deck/card/card_layout.dart';
import 'package:tap_deck/card/card_painter.dart';
import 'package:tap_deck/model/album.dart';

void main() {
  TestWidgetsFlutterBinding.ensureInitialized();

  Album album(int tracks) => Album(
        link: 'https://open.spotify.com/album/x',
        service: MusicService.spotify,
        kind: 'album',
        title: 'Paper Rivers',
        artist: 'Low Tide Motel',
        tracks: List<Track>.generate(tracks, (int i) => Track(title: 'Track ${i + 1}', seconds: 180 + i)),
      );

  test('both sides render at print size, with few and with many tracks', () async {
    for (final int count in <int>[0, 10, 26]) {
      for (final CardSide side in CardSide.values) {
        final Uint8List png = await renderCardPng(CardArt(album: album(count)), side, dpi: 150);
        // PNG signature, then the IHDR chunk with width and height.
        expect(png.sublist(1, 4), <int>[0x50, 0x4E, 0x47]);
        final ByteData header = ByteData.sublistView(png, 16, 24);
        expect(header.getUint32(0), (CardLayout.width * 150 / 25.4).round());
        expect(header.getUint32(4), (CardLayout.height * 150 / 25.4).round());
      }
    }
  });
}
