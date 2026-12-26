import 'package:flutter_test/flutter_test.dart';
import 'package:tap_deck/app.dart';
import 'package:tap_deck/app_controller.dart';
import 'package:tap_deck/model/album.dart';
import 'package:tap_deck/widgets/fox_widgets.dart';

void main() {
  test('lists load the small version of a cover', () {
    expect(CoverThumb.small('https://a.example/x/1200x1200bb.jpg'), 'https://a.example/x/200x200bb.jpg');
    expect(CoverThumb.small('https://a.example/x/1000x1000-000000-80-0-0.jpg'), 'https://a.example/x/250x250-000000-80-0-0.jpg');
    expect(CoverThumb.small('https://a.example/mine.jpg'), 'https://a.example/mine.jpg');
  });

  testWidgets('the home screen lists the saved cards', (WidgetTester tester) async {
    final AppController controller = AppController();
    controller.cards = <Album>[
      const Album(
        link: 'https://open.spotify.com/album/x',
        service: MusicService.spotify,
        kind: 'album',
        title: 'Paper Rivers',
        artist: 'Low Tide Motel',
        tracks: <Track>[Track(title: 'Glass Harbor', seconds: 221)],
      ),
    ];
    await tester.pumpWidget(TapDeckApp(controller: controller));
    expect(find.text('Cards.'), findsOneWidget);
    expect(find.text('Paper Rivers'), findsOneWidget);
    expect(find.byType(CoverThumb), findsOneWidget);
    expect(find.text('NEW CARD'), findsOneWidget);
    expect(find.text('DEVICE OFFLINE'), findsOneWidget);
  });
}
