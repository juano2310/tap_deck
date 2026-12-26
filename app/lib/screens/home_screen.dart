import 'package:flutter/material.dart';

import '../app_controller.dart';
import '../model/album.dart';
import '../services/deck_client.dart';
import '../theme/fox_theme.dart';
import '../widgets/fox_widgets.dart';
import 'card_screen.dart';
import 'device_screen.dart';
import 'new_card_screen.dart';

/// The saved cards. One headline, the list, one filled button.
class HomeScreen extends StatelessWidget {
  const HomeScreen({super.key, required this.controller});

  final AppController controller;

  @override
  Widget build(BuildContext context) {
    return ListenableBuilder(
      listenable: controller,
      builder: (BuildContext context, Widget? child) {
        final DeckStatus? deck = controller.deck;
        final String tag = deck == null
            ? (controller.bluetoothOnly ? 'Device' : 'Device offline')
            : deck.setupMode
                ? 'Setup'
                : (deck.roomName.isEmpty ? 'No room' : deck.roomName);
        final Color dot = deck == null
            ? FoxColors.faint
            : (deck.setupMode || deck.roomName.isEmpty ? FoxColors.alert : FoxColors.ok);

        final List<Widget> rows = <Widget>[
          const Headline('Cards.'),
          SectionLabel('Saved', trailing: controller.cards.length.toString().padLeft(2, '0')),
        ];
        if (controller.cards.isEmpty) {
          rows.add(const Padding(
            padding: EdgeInsets.only(top: FoxSpace.rowV),
            child: BodyText('No cards yet. Paste an album link to make the first one.'),
          ));
        }
        for (int i = 0; i < controller.cards.length; i++) {
          final Album album = controller.cards[i];
          rows.add(IndexRow(
            index: i + 1,
            title: album.title.isEmpty ? 'Untitled' : album.title,
            detail: album.artist.isEmpty ? album.service.label : '${album.artist} \u00B7 ${album.service.label}',
            onTap: () => Navigator.of(context).push(
              FoxFadeRoute<void>(CardScreen(controller: controller, album: album)),
            ),
          ));
          rows.add(const Hairline());
        }

        return FoxPage(
          top: FoxTopBar(
            left: const FoxWordmark(),
            right: InkWell(
              onTap: () => Navigator.of(context).push(FoxFadeRoute<void>(DeviceScreen(controller: controller))),
              child: Padding(
                padding: const EdgeInsets.symmetric(horizontal: 4, vertical: 14),
                child: StatusTag(label: tag, color: dot),
              ),
            ),
          ),
          body: ListView(children: rows),
          footer: ActionBar(children: <Widget>[
            FoxButton(
              label: 'New card',
              filled: true,
              onPressed: () => Navigator.of(context).push(FoxFadeRoute<void>(NewCardScreen(controller: controller))),
            ),
          ]),
        );
      },
    );
  }
}
