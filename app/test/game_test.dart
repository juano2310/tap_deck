import 'dart:convert';
import 'dart:ui' as ui;

import 'package:flutter/material.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:http/http.dart' as http;
import 'package:http/testing.dart';
import 'package:shared_preferences/shared_preferences.dart';
import 'package:tap_deck/app_controller.dart';
import 'package:tap_deck/card/card_about.dart';
import 'package:tap_deck/card/card_painter.dart';
import 'package:tap_deck/model/album.dart';
import 'package:tap_deck/screens/card_screen.dart';
import 'package:tap_deck/screens/new_card_screen.dart';
import 'package:tap_deck/services/deck_client.dart';
import 'package:tap_deck/services/game_art.dart';
import 'package:tap_deck/services/zaparoo.dart';

/// One white pixel.
const String _png =
    'iVBORw0KGgoAAAANSUhEUgAAAAEAAAABCAYAAAAfFcSJAAAADUlEQVR42mP8/5+hHgAHggJ/PchI7wAAAABJRU5ErkJggg==';

final Object? _answer = jsonDecode('''
{"results": [
  {"mediaId": 12, "name": "Paper Pilot (USA) (Rev 1)", "path": "/x/Paper Pilot.sfc", "hasCover": true,
   "zapScript": "@SNES/Paper Pilot (region:us)", "system": {"id": "SNES", "name": "Super Nintendo"},
   "tags": [{"type": "year", "tag": "1994"}]},
  {"mediaId": 13, "name": "Paper Pilot (USA) (Rev 1)", "path": "/y/Paper Pilot.sfc", "hasCover": false,
   "zapScript": "@SNES/Paper Pilot (region:us)", "system": {"id": "SNES", "name": "Super Nintendo"}, "tags": []},
  {"name": "no text for a card"}
], "pagination": {"hasNextPage": false}}''');

void main() {
  setUp(() {
    SharedPreferences.setMockInitialValues(<String, Object>{});
    GameArt.shared = GameArt(client: MockClient((http.Request request) async => http.Response('', 404)));
  });

  test('box art goes by the name, the American release first', () {
    const List<ArtFile> files = <ArtFile>[
      ArtFile('Paper Pilot (Japan)'),
      ArtFile('Paper Pilot (USA) (Beta)'),
      ArtFile('Paper Pilot (USA)'),
      ArtFile('Paper Pilot 2 (USA)'),
      ArtFile('Tale of Ink, The - A Page to the Past (USA)'),
      ArtFile('Metal Snail - Super Vehicle'),
    ];
    expect(bestArt('Paper Pilot', files)?.name, 'Paper Pilot (USA)');
    expect(bestArt('The Tale of Ink: A Page to the Past', files)?.name, startsWith('Tale of Ink'));
    expect(bestArt('Metal Snail', files)?.name, 'Metal Snail - Super Vehicle');
    expect(bestArt('Nothing Like It', files), isNull);
  });

  test('the address of the box art', () async {
    final GameArt art = GameArt(client: MockClient((http.Request request) async {
      expect(request.url.path, contains('/MAME/git/trees/'));
      return http.Response('{"tree":[{"path":"Paper Pilot.png","mode":"100644"},{"path":"x.txt","mode":"100644"}]}', 200);
    }));
    expect(
      await art.find('@Arcade/Paper Pilot (region:us)'),
      'https://raw.githubusercontent.com/libretro-thumbnails/MAME/master/Named_Boxarts/Paper%20Pilot.png',
    );
    expect(await art.find('@Unknown/Paper Pilot'), '');
    expect(await art.find('**launch.system:snes'), '');
  });

  test('the facts come out of the database files', () async {
    const String body = 'clrmamepro (\n\tname "Some System"\n)\n\ngame (\n\tcomment "Paper Pilot (Japan)"\n\tusers 1\n'
        '\trom ( crc 1 )\n)\n\ngame (\n\tcomment "Paper Pilot (USA)"\n\tusers 2\n\trom ( crc 2 )\n)\n';
    expect(factFrom(body, 'Paper Pilot', 'users'), '2');
    expect(factFrom(body, 'Paper Pilot', 'genre'), '');
    expect(factFrom(body, 'Something Else', 'users'), '');

    final GameArt art = GameArt(client: MockClient((http.Request request) async {
      return request.url.path.contains('/maxusers/') ? http.Response(body, 200) : http.Response('', 404);
    }));
    expect(await art.facts('@SNES/Paper Pilot (region:us)'), <String, String>{'Players': '2'});
  });

  test('the back of a game renders, with everything and with nothing', () async {
    final Album bare = cardFromText('@SNES/Paper Pilot');
    final Album full = bare.copyWith(
      about: List<String>.filled(60, 'jump').join(' '),
      facts: <String, String>{for (int i = 0; i < 20; i++) 'Fact $i': 'Value $i'},
    );
    expect(Album.fromJson(full.toJson()).facts, full.facts);
    for (final Album card in <Album>[bare, full]) {
      final ui.Image snap = await decodeImage(base64Decode(_png));
      expect(await renderCardPng(CardArt(album: card), CardSide.back, dpi: 150), isNotEmpty);
      expect(await renderCardPng(CardArt(album: card, snap: snap), CardSide.back, dpi: 150), isNotEmpty);
    }
  });

  testWidgets('a card is removed after a yes only', (WidgetTester tester) async {
    tester.view.physicalSize = const Size(1000, 1800);
    tester.view.devicePixelRatio = 1;
    addTearDown(tester.view.reset);
    final AppController controller = AppController();
    final Album card = cardFromText('@SNES/Paper Pilot');
    await controller.saveCard(card);
    await tester.pumpWidget(MaterialApp(home: CardScreen(controller: controller, album: card)));
    await tester.pumpAndSettle();
    await tester.tap(find.text('Remove'));
    await tester.pumpAndSettle();
    expect(controller.cards, hasLength(1));
    await tester.tap(find.text('KEEP'));
    await tester.pumpAndSettle();
    expect(find.text('Remove'), findsOneWidget);
    await tester.tap(find.text('Remove'));
    await tester.pumpAndSettle();
    await tester.tap(find.text('REMOVE'));
    await tester.pumpAndSettle();
    expect(controller.cards, isEmpty);
  });

  test('what starts a game', () {
    expect(isGameText('@SNES/Paper Pilot (region:us)'), isTrue);
    expect(isGameText('**launch.system:snes'), isTrue);
    expect(isGameText('@SNES'), isFalse);
    expect(isGameText('@/x'), isFalse);
    expect(isGameText('**delay:1||@SNES/x'), isFalse);
    expect(isGameText('https://open.spotify.com/album/1'), isFalse);
  });

  test('typed text gives a card', () {
    final Album card = cardFromText(' @SNES/Paper Pilot (region:us) ');
    expect(card.isGame, isTrue);
    expect(card.link, '@SNES/Paper Pilot (region:us)');
    expect(card.title, 'Paper Pilot');
    expect(card.artist, 'SNES');
    expect(card.source, 'MiSTer');
    expect(isDescribed(card), isTrue);
    expect(describe(card), 'A game for SNES.');
    expect(Album.fromJson(card.toJson()).isGame, isTrue);
  });

  test('the answer to a search is read, each card text once', () {
    final List<Game> games = parseGames(_answer);
    expect(games, hasLength(1));
    expect(games.single.title, 'Paper Pilot');
    expect(games.single.version, 'USA Rev 1');
    expect(games.single.system, 'Super Nintendo');
    expect(games.single.card().facts, <String, String>{'Year': '1994'});
    expect(parseGames(null), isEmpty);
  });

  test('addresses', () {
    expect(Zaparoo('mister.local').uri.toString(), 'ws://mister.local:7497/api/v0.1');
    expect(Zaparoo('10.0.0.5:8000').uri.toString(), 'ws://10.0.0.5:8000/api/v0.1');
  });

  test('the status tells about the MiSTer, and an older one does not', () {
    final DeckStatus now = DeckStatus.fromJson(<String, Object?>{
      'use': 'both',
      'mister': <String, Object?>{'address': 'mister.local', 'connected': true},
      'game': <String, Object?>{'running': true, 'title': 'Paper Pilot', 'system': 'SNES'},
    });
    expect(now.use, 'both');
    expect(now.mister, 'mister.local');
    expect(now.gameRunning, isTrue);
    expect(DeckStatus.fromJson(<String, Object?>{}).use, '');
  });

  testWidgets('a game found on the MiSTer becomes a card with its picture', (WidgetTester tester) async {
    tester.view.physicalSize = const Size(1000, 1400);
    tester.view.devicePixelRatio = 1;
    addTearDown(tester.view.reset);
    final AppController controller = AppController();
    final List<String> asked = <String>[];
    await tester.pumpWidget(MaterialApp(
      home: NewCardScreen(
        controller: controller,
        openMister: (String address) => Zaparoo(address, ask: (String method, Map<String, Object?> params) async {
          asked.add('$address $method');
          return method == 'media.search'
              ? _answer
              : <String, Object?>{'contentType': 'image/png', 'data': _png};
        }),
      ),
    ));
    await tester.tap(find.text('GAME'));
    await tester.pumpAndSettle();
    await tester.enterText(find.byType(TextField).at(0), 'mister.local');
    await tester.enterText(find.byType(TextField).at(1), 'paper');
    await tester.pump();
    await tester.tap(find.text('FIND'));
    await tester.pumpAndSettle();
    await tester.tap(find.text('Paper Pilot'));
    await tester.pumpAndSettle();
    expect(find.text('Program a card'), findsOneWidget);
    expect(asked, <String>['mister.local media.search', 'mister.local media.image']);
    final Album card = controller.cards.single;
    expect(card.link, '@SNES/Paper Pilot (region:us)');
    expect(card.coverUrl, startsWith('data:image/png;base64,'));
  });
}
