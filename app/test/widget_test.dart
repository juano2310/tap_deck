import 'package:flutter_test/flutter_test.dart';
import 'package:tap_deck/app.dart';
import 'package:tap_deck/app_controller.dart';
import 'package:tap_deck/model/album.dart';

void main() {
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
    expect(find.text('NEW CARD'), findsOneWidget);
    expect(find.text('DEVICE OFFLINE'), findsOneWidget);
  });
}
