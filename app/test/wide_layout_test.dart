import 'package:flutter/material.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:http/http.dart' as http;
import 'package:http/testing.dart';
import 'package:shared_preferences/shared_preferences.dart';
import 'package:tap_deck/app.dart';
import 'package:tap_deck/app_controller.dart';
import 'package:tap_deck/model/album.dart';
import 'package:tap_deck/services/deck_client.dart';
import 'package:tap_deck/services/zaparoo.dart';
import 'package:tap_deck/theme/fox_theme.dart';
import 'package:tap_deck/widgets/fox_widgets.dart';

const Size phone = Size(400, 800);
const Size tablet = Size(1180, 820);
const Size desktop = Size(1600, 1000);

Album album(String id, String title) => Album(
      link: 'https://open.spotify.com/album/$id',
      service: MusicService.spotify,
      kind: 'album',
      title: title,
      artist: 'Low Tide Motel',
      tracks: const <Track>[Track(title: 'Glass Harbor', seconds: 221)],
    );

AppController twoCards({DeckClient Function(String address)? open}) {
  return AppController(open: open)..cards = <Album>[album('a', 'Paper Rivers'), album('b', 'Night Ferry')];
}

/// A device that plays in the kitchen and knows two rooms. Its firmware is from before
/// 0.2.0, so the screen does not go looking for an update.
DeckClient deviceAt(String address) {
  return DeckClient(address, client: MockClient((http.Request request) async {
    if (request.url.path == '/api/rooms') {
      return http.Response(
        '[{"uuid":"1","name":"Kitchen","selected":true},{"uuid":"2","name":"Study","selected":false}]',
        200,
      );
    }
    return http.Response(
      '{"version":"0.1.0","ip":"192.168.1.57","wifi":{"ap":false,"ssid":"home"},"reader":true,'
      '"speakers":true,"room":{"name":"Kitchen"},"state":"playing","track":{"title":"Glass Harbor"}}',
      200,
    );
  }));
}

Future<void> resize(WidgetTester tester, Size size) async {
  tester.view.physicalSize = size;
  tester.view.devicePixelRatio = 1;
  await tester.pumpAndSettle();
}

Future<void> show(WidgetTester tester, Size size, AppController controller) async {
  tester.view.physicalSize = size;
  tester.view.devicePixelRatio = 1;
  addTearDown(tester.view.reset);
  await tester.pumpWidget(TapDeckApp(controller: controller));
  await tester.pumpAndSettle();
}

/// The word on the left of the top bar. The card artwork has a "Back" of its own.
Finder leave(String label) => find.widgetWithText(FoxTextAction, label);

bool selected(WidgetTester tester, String title) {
  return tester.widget<IndexRow>(find.widgetWithText(IndexRow, title)).selected;
}

void main() {
  setUp(() => SharedPreferences.setMockInitialValues(<String, Object>{}));

  testWidgets('a phone shows one screen at a time', (WidgetTester tester) async {
    await show(tester, phone, twoCards());
    expect(find.text('Cards.'), findsOneWidget);
    expect(find.text('Choose a card, or make a new one.'), findsNothing);

    await tester.tap(find.text('Paper Rivers'));
    await tester.pumpAndSettle();
    expect(find.text('Program a card'), findsOneWidget);
    expect(leave('BACK'), findsOneWidget);
    expect(find.text('Cards.'), findsNothing);

    await tester.tap(leave('BACK'));
    await tester.pumpAndSettle();
    expect(find.text('Cards.'), findsOneWidget);
    expect(find.text('Program a card'), findsNothing);
  });

  testWidgets('a phone on its side still shows one screen at a time', (WidgetTester tester) async {
    tester.view.padding = const FakeViewPadding(left: 59, right: 59, bottom: 21);
    await show(tester, const Size(932, 430), twoCards());
    expect(find.text('Cards.'), findsOneWidget);
    expect(find.text('Choose a card, or make a new one.'), findsNothing);
    await tester.tap(find.text('Paper Rivers'));
    await tester.pumpAndSettle();
    expect(leave('BACK'), findsOneWidget);
    expect(find.text('Cards.'), findsNothing);
  });

  testWidgets('a wide screen opens the card beside the list', (WidgetTester tester) async {
    await show(tester, tablet, twoCards());
    expect(find.text('Cards.'), findsOneWidget);
    expect(find.text('Choose a card, or make a new one.'), findsOneWidget);

    await tester.tap(find.text('Paper Rivers'));
    await tester.pumpAndSettle();
    expect(find.text('Cards.'), findsOneWidget);
    expect(find.text('Program a card'), findsOneWidget);
    expect(leave('CLOSE'), findsOneWidget);
    expect(leave('BACK'), findsNothing);
    expect(selected(tester, 'Paper Rivers'), isTrue);
    expect(selected(tester, 'Night Ferry'), isFalse);
    // The list is on the left, the card on the right.
    expect(tester.getTopLeft(find.text('Program a card')).dx, greaterThan(tester.getTopRight(find.text('Cards.')).dx));

    // Another card takes its place, it does not pile up on it.
    await tester.tap(find.text('Night Ferry'));
    await tester.pumpAndSettle();
    expect(find.text('Program a card'), findsOneWidget);
    expect(leave('CLOSE'), findsOneWidget);
    expect(selected(tester, 'Paper Rivers'), isFalse);
    expect(selected(tester, 'Night Ferry'), isTrue);

    // A screen opened from the card goes back to the card.
    await tester.tap(find.text('Program a card'));
    await tester.pumpAndSettle();
    expect(find.text('Program a card.'), findsOneWidget);
    expect(leave('BACK'), findsOneWidget);
    expect(find.text('Cards.'), findsOneWidget);
    await tester.tap(leave('BACK'));
    await tester.pumpAndSettle();

    await tester.tap(leave('CLOSE'));
    await tester.pumpAndSettle();
    expect(find.text('Choose a card, or make a new one.'), findsOneWidget);
    expect(selected(tester, 'Night Ferry'), isFalse);
  });

  testWidgets('a card starts white, and the background goes on to clear and black', (WidgetTester tester) async {
    final AppController controller = twoCards();
    await show(tester, tablet, controller);
    await tester.tap(find.text('Paper Rivers'));
    await tester.pumpAndSettle();
    expect(find.text('White'), findsOneWidget);
    for (final String next in <String>['Clear', 'Black', 'White']) {
      await tester.tap(find.text('Background'));
      await tester.pumpAndSettle();
      expect(find.text(next), findsOneWidget);
      expect(controller.cards.first.ground.name, next.toLowerCase());
    }
  });

  testWidgets('the list shows music, games or both', (WidgetTester tester) async {
    final AppController controller = twoCards();
    await show(tester, phone, controller);
    expect(find.text('GAMES'), findsNothing); // nothing to choose between
    await controller.saveCard(cardFromText('@SNES/Paper Pilot'));
    await tester.pumpAndSettle();
    await tester.tap(find.text('GAMES'));
    await tester.pumpAndSettle();
    expect(find.text('Paper Pilot'), findsOneWidget);
    expect(find.text('Paper Rivers'), findsNothing);
    await tester.tap(find.text('MUSIC'));
    await tester.pumpAndSettle();
    expect(find.text('Paper Pilot'), findsNothing);
    expect(find.text('Paper Rivers'), findsOneWidget);
    await tester.tap(find.text('ALL'));
    await tester.pumpAndSettle();
    expect(find.byType(IndexRow), findsNWidgets(3));
  });

  testWidgets('removing the open card empties the pane', (WidgetTester tester) async {
    final AppController controller = twoCards();
    await show(tester, tablet, controller);
    await tester.tap(find.text('Paper Rivers'));
    await tester.pumpAndSettle();
    await tester.tap(find.text('Remove'));
    await tester.pumpAndSettle();
    await tester.ensureVisible(find.text('REMOVE'));
    await tester.tap(find.text('REMOVE'));
    await tester.pumpAndSettle();
    expect(controller.cards.single.title, 'Night Ferry');
    expect(find.text('Paper Rivers'), findsNothing);
    expect(find.text('Choose a card, or make a new one.'), findsOneWidget);
  });

  testWidgets('a screen stays open, with what was typed, when the width changes', (WidgetTester tester) async {
    await show(tester, tablet, twoCards());
    await tester.tap(find.text('NEW CARD'));
    await tester.pumpAndSettle();
    await tester.enterText(find.byType(TextField), 'https://open.spotify.com/album/c');
    expect(leave('CLOSE'), findsOneWidget);

    await resize(tester, phone);
    expect(find.text('https://open.spotify.com/album/c'), findsOneWidget);
    expect(leave('BACK'), findsOneWidget);
    expect(find.text('Cards.'), findsNothing);

    await resize(tester, desktop);
    expect(find.text('https://open.spotify.com/album/c'), findsOneWidget);
    expect(leave('CLOSE'), findsOneWidget);
    expect(find.text('Cards.'), findsOneWidget);
  });

  testWidgets('a wide pane sets the card artwork beside its rows', (WidgetTester tester) async {
    await show(tester, desktop, twoCards());
    await tester.tap(find.text('Paper Rivers'));
    await tester.pumpAndSettle();
    expect(tester.getTopLeft(find.text('CARD')).dx, greaterThan(tester.getTopRight(find.text('FRONT')).dx));
    expect(tester.getTopLeft(find.text('CARD')).dy, lessThan(tester.getBottomLeft(find.text('FRONT')).dy));

    await resize(tester, phone);
    expect(tester.getTopLeft(find.text('CARD')).dy, greaterThan(tester.getBottomLeft(find.text('FRONT')).dy));
  });

  testWidgets('a wide pane sets what plays and the rooms beside the device', (WidgetTester tester) async {
    final AppController controller = twoCards(open: deviceAt);
    await controller.refreshDeck();
    await show(tester, desktop, controller);
    await tester.tap(find.text('KITCHEN'));
    await tester.pumpAndSettle();
    expect(find.text('Study'), findsOneWidget);
    expect(find.text('LINKED'), findsOneWidget);

    final Offset wifi = tester.getTopLeft(find.text('WI-FI'));
    final Offset playing = tester.getTopLeft(find.text('NOW PLAYING'));
    expect(playing.dx, greaterThan(wifi.dx));
    expect(playing.dy, tester.getTopLeft(find.text('ADDRESS').first).dy);

    expect(find.text('SCREEN BRIGHTNESS'), findsNothing); // this firmware cannot change it

    // One column on a phone, in the old order.
    await resize(tester, phone);
    expect(tester.getTopLeft(find.text('NOW PLAYING')).dx, tester.getTopLeft(find.text('ADDRESS').first).dx);
    expect(leave('BACK'), findsOneWidget);
  });

  testWidgets('the brightness of the screen is changed with one tap', (WidgetTester tester) async {
    String level = 'high';
    final AppController controller = twoCards(
      open: (String address) => DeckClient(address, client: MockClient((http.Request request) async {
        if (request.url.path == '/api/rooms') {
          return http.Response('[]', 200);
        }
        if (request.url.path == '/api/brightness') {
          level = request.bodyFields['level']!;
          return http.Response('{"ok":true}', 200);
        }
        return http.Response(
          '{"version":"0.1.0","ip":"192.168.1.57","room":{"name":"Kitchen"},"brightness":"$level"}',
          200,
        );
      })),
    );
    bool chosen(String label) =>
        tester.widget<FoxLabel>(find.widgetWithText(FoxLabel, label)).color == FoxColors.text;
    await controller.refreshDeck();
    await show(tester, desktop, controller);
    await tester.tap(find.text('KITCHEN'));
    await tester.pumpAndSettle();
    expect(chosen('HIGH'), isTrue);
    await tester.ensureVisible(find.text('NIGHT'));
    await tester.tap(find.text('NIGHT'));
    await tester.pumpAndSettle();
    expect(level, 'night');
    expect(chosen('NIGHT'), isTrue);
    expect(chosen('HIGH'), isFalse);
  });

  testWidgets('shuffle is turned on and off with one tap, where the firmware has it', (WidgetTester tester) async {
    bool? shuffle;
    final AppController controller = twoCards(
      open: (String address) => DeckClient(address, client: MockClient((http.Request request) async {
        if (request.url.path == '/api/rooms') {
          return http.Response('[]', 200);
        }
        if (request.url.path == '/api/shuffle') {
          shuffle = request.bodyFields['state'] == 'on';
          return http.Response('{"ok":true}', 200);
        }
        final String has = shuffle == null ? '' : ',"shuffle":$shuffle';
        return http.Response('{"version":"0.1.0","ip":"192.168.1.57","room":{"name":"Kitchen"}$has}', 200);
      })),
    );
    bool chosen(String label) =>
        tester.widget<FoxLabel>(find.widgetWithText(FoxLabel, label)).color == FoxColors.text;
    await controller.refreshDeck();
    await show(tester, desktop, controller);
    await tester.tap(find.text('KITCHEN'));
    await tester.pumpAndSettle();
    expect(find.text('SHUFFLE'), findsNothing);

    shuffle = false;
    await controller.refreshDeck();
    await tester.pumpAndSettle();
    expect(chosen('OFF'), isTrue);
    await tester.ensureVisible(find.text('ON'));
    await tester.tap(find.text('ON'));
    await tester.pumpAndSettle();
    expect(shuffle, isTrue);
    expect(chosen('ON'), isTrue);
    await tester.tap(find.text('OFF'));
    await tester.pumpAndSettle();
    expect(shuffle, isFalse);
    expect(chosen('OFF'), isTrue);
  });

  testWidgets('the volume follows a drag, and a tap leaves it alone', (WidgetTester tester) async {
    int volume = 30;
    int requests = 0;
    final AppController controller = twoCards(
      open: (String address) => DeckClient(address, client: MockClient((http.Request request) async {
        if (request.url.path == '/api/rooms') {
          return http.Response('[]', 200);
        }
        if (request.url.path == '/api/volume') {
          requests++;
          volume = int.parse(request.bodyFields['level']!);
          return http.Response('{"ok":true}', 200);
        }
        return http.Response(
          '{"version":"0.1.0","ip":"192.168.1.57","room":{"name":"Kitchen"},"volume":$volume}',
          200,
        );
      })),
    );
    await controller.refreshDeck();
    await show(tester, desktop, controller);
    await tester.tap(find.text('KITCHEN'));
    await tester.pumpAndSettle();
    final Finder slider = find.byType(Slider);
    await tester.ensureVisible(slider);
    expect(find.widgetWithText(SectionLabel, '30'), findsOneWidget);

    await tester.tapAt(tester.getTopRight(slider) + const Offset(-40, 24));
    await tester.pumpAndSettle();
    expect(requests, 0);

    await tester.drag(slider, const Offset(120, 0));
    await tester.pumpAndSettle();
    expect(volume, greaterThan(30));
    expect(volume, lessThan(100));
    expect(find.widgetWithText(SectionLabel, '$volume'), findsOneWidget);
  });

  testWidgets('with a game and music at once, one tap changes what the screen shows', (WidgetTester tester) async {
    bool game = true;
    String state = 'playing';
    final AppController controller = twoCards(
      open: (String address) => DeckClient(address, client: MockClient((http.Request request) async {
        if (request.url.path == '/api/rooms') {
          return http.Response('[]', 200);
        }
        if (request.url.path == '/api/show') {
          game = request.bodyFields['what'] == 'game';
          return http.Response('{"ok":true}', 200);
        }
        return http.Response(
          '{"version":"0.1.0","ip":"192.168.1.57","room":{"name":"Kitchen"},"state":"$state",'
          '"track":{"title":"Glass Harbor"},"game":{"running":true,"title":"Paper Pilot","front":$game}}',
          200,
        );
      })),
    );
    await controller.refreshDeck();
    await show(tester, desktop, controller);
    await tester.tap(find.text('KITCHEN'));
    await tester.pumpAndSettle();
    expect(find.text('ON ITS SCREEN'), findsOneWidget);
    expect(find.text('VOLUME'), findsNothing); // this firmware cannot set it
    await tester.ensureVisible(find.text('MUSIC'));
    await tester.tap(find.text('MUSIC'));
    await tester.pumpAndSettle();
    expect(game, isFalse);

    state = 'stopped';
    await controller.refreshDeck();
    await tester.pumpAndSettle();
    expect(find.text('ON ITS SCREEN'), findsNothing);
  });
}
