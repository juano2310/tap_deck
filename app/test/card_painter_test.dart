import 'dart:typed_data';
import 'dart:ui' as ui;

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

  test('the ground is printed black or white, or left clear', () async {
    const Map<CardGround, List<int>> corner = <CardGround, List<int>>{
      CardGround.black: <int>[10, 10, 9, 255],
      CardGround.white: <int>[255, 255, 255, 255],
      CardGround.clear: <int>[0, 0, 0, 0],
    };
    for (final CardGround ground in CardGround.values) {
      for (final CardSide side in CardSide.values) {
        final CardArt art = CardArt(album: album(10).copyWith(ground: ground));
        final ui.Image image = await decodeImage(await renderCardPng(art, side, dpi: 150));
        final ByteData pixels = (await image.toByteData())!;
        // The last pixel: bottom right, where nothing but the ground is drawn.
        expect(pixels.buffer.asUint8List().sublist(pixels.lengthInBytes - 4), corner[ground], reason: '$ground $side');
      }
    }
  });

  test('the ground is saved with the card, and older cards are black', () {
    final Map<String, Object?> json = album(1).copyWith(ground: CardGround.white).toJson();
    expect(Album.fromJson(json).ground, CardGround.white);
    json.remove('ground');
    expect(Album.fromJson(json).ground, CardGround.black);
  });
}
