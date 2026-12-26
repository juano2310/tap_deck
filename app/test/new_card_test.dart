import 'package:flutter/material.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:shared_preferences/shared_preferences.dart';
import 'package:tap_deck/app_controller.dart';
import 'package:tap_deck/model/album.dart';
import 'package:tap_deck/screens/new_card_screen.dart';
import 'package:tap_deck/services/album_lookup.dart';

import 'scripted_lookup.dart';

void main() {
  setUp(() => SharedPreferences.setMockInitialValues(<String, Object>{}));

  Future<AppController> open(WidgetTester tester, {MusicService? service, AlbumLookup? lookup}) async {
    tester.view.physicalSize = const Size(1000, 1400);
    tester.view.devicePixelRatio = 1;
    addTearDown(tester.view.reset);
    final AppController controller = AppController();
    if (service != null) {
      await controller.setService(service);
    }
    await tester.pumpWidget(MaterialApp(home: NewCardScreen(controller: controller, lookup: lookup ?? scripted())));
    return controller;
  }

  testWidgets('typing a name finds the album, choosing it makes the card', (WidgetTester tester) async {
    final AppController controller = await open(tester, service: MusicService.appleMusic);
    await tester.enterText(find.byType(TextField), 'paper rivers');
    await tester.pump(const Duration(seconds: 1)); // the typing has stopped
    await tester.pumpAndSettle();
    expect(find.text('LOW TIDE MOTEL'), findsOneWidget);
    expect(find.text('2019 \u00B7 2 TRACKS'), findsOneWidget);

    await tester.tap(find.byType(FoundRow));
    await tester.pumpAndSettle();
    expect(find.text('Program a card'), findsOneWidget);
    expect(controller.cards.single.link, 'https://music.apple.com/us/album/1234');
  });

  testWidgets('a Spotify card gets its link from MusicBrainz', (WidgetTester tester) async {
    final AppController controller = await open(tester);
    await tester.enterText(find.byType(TextField), 'paper rivers');
    await tester.tap(find.text('FIND'));
    await tester.pumpAndSettle();
    await tester.tap(find.byType(FoundRow));
    await tester.pumpAndSettle();
    expect(find.text('Program a card'), findsOneWidget);
    expect(controller.cards.single.service, MusicService.spotify);
    expect(controller.cards.single.link, 'https://open.spotify.com/album/two');
  });

  testWidgets('without a link from MusicBrainz it asks for one', (WidgetTester tester) async {
    final AppController controller = await open(tester, lookup: scripted(musicBrainz: false));
    await tester.enterText(find.byType(TextField), 'paper rivers');
    await tester.tap(find.text('FIND'));
    await tester.pumpAndSettle();
    await tester.tap(find.byType(FoundRow));
    await tester.pumpAndSettle();
    expect(find.text('One link.'), findsOneWidget);
    expect(controller.cards, isEmpty);

    await tester.enterText(find.byType(TextField), 'https://www.deezer.com/album/9');
    await tester.tap(find.text('MAKE CARD'));
    await tester.pumpAndSettle();
    expect(find.text('That is not a link to an album on Spotify.'), findsOneWidget);

    await tester.enterText(find.byType(TextField), 'https://open.spotify.com/album/mine');
    await tester.tap(find.text('MAKE CARD'));
    await tester.pumpAndSettle();
    expect(find.text('Program a card'), findsOneWidget);
    expect(controller.cards.single.link, 'https://open.spotify.com/album/mine');
    expect(controller.cards.single.tracks.length, 2);
  });

  testWidgets('a pasted link nobody has the songs of asks which album it is', (WidgetTester tester) async {
    final AppController controller = await open(tester, lookup: scripted(musicBrainz: false));
    await tester.enterText(find.byType(TextField), 'https://open.spotify.com/album/mine');
    await tester.pump(); // the button now says what it does with a link
    await tester.tap(find.text('USE LINK'));
    await tester.pumpAndSettle();
    expect(find.text('WHICH ONE IS IT?'), findsOneWidget);
    await tester.tap(find.byType(FoundRow));
    await tester.pumpAndSettle();
    expect(controller.cards.single.link, 'https://open.spotify.com/album/mine');
    expect(controller.cards.single.artist, 'Low Tide Motel');
  });

  testWidgets('Find puts the keyboard away, so that what was found can be seen', (WidgetTester tester) async {
    await open(tester);
    await tester.enterText(find.byType(TextField), 'paper rivers');
    expect(tester.widget<EditableText>(find.byType(EditableText)).focusNode.hasFocus, isTrue);
    await tester.tap(find.text('FIND'));
    await tester.pumpAndSettle();
    expect(tester.widget<EditableText>(find.byType(EditableText)).focusNode.hasFocus, isFalse);
    expect(find.byType(FoundRow), findsOneWidget);
  });

  testWidgets('playlists: searched on Deezer, looked for elsewhere on the others', (WidgetTester tester) async {
    final AppController controller = await open(tester);
    await tester.tap(find.text('PLAYLISTS'));
    await tester.pumpAndSettle();
    expect(find.text('Search on Spotify'), findsOneWidget);

    await tester.tap(find.text('DEEZER'));
    await tester.pumpAndSettle();
    expect(find.text('Search on Spotify'), findsNothing);
    await tester.enterText(find.byType(TextField), 'ferry');
    await tester.tap(find.text('FIND'));
    await tester.pumpAndSettle();
    await tester.tap(find.byType(FoundRow));
    await tester.pumpAndSettle();
    expect(controller.cards.single.kind, 'playlist');
    expect(controller.cards.single.link, 'https://www.deezer.com/playlist/77');
  });
}
