import 'dart:async';

import 'package:flutter/material.dart';

import '../app_controller.dart';
import '../model/album.dart';
import '../services/deck_client.dart';
import '../theme/fox_theme.dart';
import '../widgets/fox_pane.dart';
import '../widgets/fox_widgets.dart';
import 'card_screen.dart';
import 'device_screen.dart';
import 'new_card_screen.dart';

/// The frame of the app. On a phone it shows one screen at a time, the card list first.
/// On a wide screen (a tablet, a browser window) the card list stays on the left and the
/// other screens open in the pane beside it.
///
/// Both layouts use the same navigator, so a screen stays open, with what was typed and
/// what was running, when the window is resized or the tablet is turned.
class HomeScreen extends StatefulWidget {
  const HomeScreen({super.key, required this.controller});

  final AppController controller;

  @override
  State<HomeScreen> createState() => _HomeScreenState();
}

class _HomeScreenState extends State<HomeScreen> {
  final GlobalKey<NavigatorState> _pane = GlobalKey<NavigatorState>();
  late final _PaneWatch _watch = _PaneWatch(this);

  /// The screens in the pane, the one under all others first.
  final List<Route<dynamic>> _routes = <Route<dynamic>>[];

  /// The screen that was opened from the card list, null when none is open.
  Route<dynamic>? _first;
  bool _telling = false;

  @override
  void initState() {
    super.initState();
    // The web site's "Design your card" link leads to app/?new.
    if (Uri.base.queryParameters.containsKey('new')) {
      WidgetsBinding.instance.addPostFrameCallback((Duration time) {
        if (mounted) {
          _openNew();
        }
      });
    }
  }

  /// Navigator changes can arrive in the middle of a build, so the rebuild waits a moment.
  void _tell() {
    if (_telling) {
      return;
    }
    _telling = true;
    scheduleMicrotask(() {
      _telling = false;
      if (mounted) {
        setState(() {});
      }
    });
  }

  void _added(Route<dynamic> route) {
    _routes.add(route);
    _tell();
  }

  void _gone(Route<dynamic> route) {
    _routes.remove(route);
    if (identical(route, _first)) {
      _first = null;
    }
    _tell();
  }

  void _replaced(Route<dynamic> route, Route<dynamic> old) {
    final int at = _routes.indexOf(old);
    if (at >= 0) {
      _routes[at] = route;
    }
    if (identical(old, _first)) {
      _first = route;
    }
    _tell();
  }

  /// Opens a screen from the card list, in place of whatever is open.
  void _open(String name, Widget page, {String? link}) {
    final Route<dynamic>? first = _first;
    final bool onTop = _routes.isNotEmpty && identical(_routes.last, first);
    if (onTop && first!.settings.name == name && first.settings.arguments == link) {
      return; // already showing
    }
    if (_routes.isNotEmpty && _routes.last.popDisposition == RoutePopDisposition.doNotPop) {
      return; // the open screen cannot be left now: an update is running
    }
    final Route<void> route = FoxFadeRoute<void>(page, settings: RouteSettings(name: name, arguments: link));
    _first = route;
    _pane.currentState!.pushAndRemoveUntil(route, (Route<dynamic> r) => r.isFirst);
    _tell();
  }

  void _openCard(Album album) {
    _open(CardScreen.routeName, CardScreen(controller: widget.controller, album: album), link: album.link);
  }

  void _openNew() => _open('new', NewCardScreen(controller: widget.controller));

  void _openDevice() => _open('device', DeviceScreen(controller: widget.controller));

  void _update() => _open('update', DeviceScreen(controller: widget.controller, update: true));

  Widget _list({required bool wide}) {
    final Route<dynamic>? first = _first;
    return CardList(
      controller: widget.controller,
      open: wide && first != null && first.settings.name == CardScreen.routeName
          ? first.settings.arguments as String?
          : null,
      onCard: _openCard,
      onNew: _openNew,
      onDevice: _openDevice,
      onUpdate: _update,
    );
  }

  @override
  Widget build(BuildContext context) {
    return LayoutBuilder(
      builder: (BuildContext context, BoxConstraints box) {
        final EdgeInsets inset = MediaQuery.paddingOf(context);
        final double room = box.maxWidth - inset.horizontal;
        // A phone on its side is wide enough but too low for a list and a pane.
        final bool wide = room >= FoxSpace.wide && box.maxHeight >= FoxSpace.wideHeight;
        return FoxPane(
          wide: wide,
          first: _first,
          child: ColoredBox(
            color: FoxColors.bg,
            child: Row(
              crossAxisAlignment: CrossAxisAlignment.stretch,
              children: <Widget>[
                if (wide)
                  SizedBox(
                    width: (room * 0.3).clamp(320.0, 400.0) + inset.left,
                    child: MediaQuery.removePadding(context: context, removeRight: true, child: _list(wide: true)),
                  ),
                if (wide) const SafeArea(left: false, right: false, child: VerticalHairline()),
                Expanded(
                  child: MediaQuery.removePadding(
                    context: context,
                    removeLeft: wide,
                    // The system's back button goes back in the pane.
                    child: NavigatorPopHandler<Object?>(
                      onPopWithResult: (Object? result) => _pane.currentState?.maybePop(),
                      child: Navigator(
                        key: _pane,
                        observers: <NavigatorObserver>[_watch],
                        onGenerateRoute: (RouteSettings settings) => PageRouteBuilder<void>(
                          settings: settings,
                          pageBuilder: (BuildContext context, Animation<double> a, Animation<double> b) => _Under(
                            controller: widget.controller,
                            list: () => _list(wide: false),
                          ),
                        ),
                      ),
                    ),
                  ),
                ),
              ],
            ),
          ),
        );
      },
    );
  }
}

/// Keeps the list of the pane's screens for [_HomeScreenState].
class _PaneWatch extends NavigatorObserver {
  _PaneWatch(this.home);

  final _HomeScreenState home;

  @override
  void didPush(Route<dynamic> route, Route<dynamic>? previousRoute) => home._added(route);

  @override
  void didPop(Route<dynamic> route, Route<dynamic>? previousRoute) => home._gone(route);

  @override
  void didRemove(Route<dynamic> route, Route<dynamic>? previousRoute) => home._gone(route);

  @override
  void didReplace({Route<dynamic>? newRoute, Route<dynamic>? oldRoute}) {
    if (newRoute != null && oldRoute != null) {
      home._replaced(newRoute, oldRoute);
    }
  }
}

/// What lies under every other screen of the pane: the card list on a phone, and on a wide
/// screen, where the list has its own place, a pane with nothing open.
class _Under extends StatelessWidget {
  const _Under({required this.controller, required this.list});

  final AppController controller;
  final Widget Function() list;

  @override
  Widget build(BuildContext context) {
    final bool wide = FoxPane.maybeOf(context)?.wide ?? false;
    if (!wide) {
      return list();
    }
    return FoxPage(
      top: const FoxTopBar(left: SizedBox.shrink()),
      body: ListenableBuilder(
        listenable: controller,
        builder: (BuildContext context, Widget? child) => Padding(
          padding: const EdgeInsets.only(top: 40),
          child: BodyText(controller.cards.isEmpty ? '' : 'Choose a card, or make a new one.'),
        ),
      ),
    );
  }
}

/// The saved cards. One headline, the list, one filled button.
class CardList extends StatelessWidget {
  const CardList({
    super.key,
    required this.controller,
    required this.onCard,
    required this.onNew,
    required this.onDevice,
    required this.onUpdate,
    this.open,
  });

  final AppController controller;
  final ValueChanged<Album> onCard;
  final VoidCallback onNew;
  final VoidCallback onDevice;
  final VoidCallback onUpdate;

  /// The link of the card that is open beside the list, null when none is.
  final String? open;

  @override
  Widget build(BuildContext context) {
    return ListenableBuilder(
      listenable: controller,
      builder: (BuildContext context, Widget? child) {
        final DeckStatus? deck = controller.deck;
        final String? fresh = controller.newFirmware;
        // A device for games only has no room.
        final bool games = deck != null && deck.use == 'games';
        final String tag = deck == null
            ? (controller.bluetoothOnly ? 'Device' : 'Device offline')
            : deck.setupMode
                ? 'Setup'
                : games
                ? (deck.misterConnected ? 'MiSTer' : 'MiSTer offline')
                : (deck.roomName.isEmpty ? 'No room' : deck.roomName);
        final Color dot = deck == null
            ? FoxColors.faint
            : (deck.setupMode || (games ? !deck.misterConnected : deck.roomName.isEmpty) ? FoxColors.alert : FoxColors.ok);

        final List<Widget> rows = <Widget>[
          const Headline('Cards.'),
          if (fresh != null) ...<Widget>[
            const Hairline(),
            Padding(
              padding: const EdgeInsets.symmetric(horizontal: FoxSpace.page, vertical: FoxSpace.rowV),
              child: Row(
                children: <Widget>[
                  Expanded(
                    child: Column(
                      crossAxisAlignment: CrossAxisAlignment.start,
                      children: <Widget>[
                        const Text('New firmware', style: FoxText.row),
                        const SizedBox(height: 4),
                        FoxLabel('Version $fresh'),
                      ],
                    ),
                  ),
                  const SizedBox(width: 12),
                  FoxButton(label: 'Update', onPressed: onUpdate),
                ],
              ),
            ),
            if (!controller.mixed) ...const <Widget>[Hairline(), SizedBox(height: 32)],
          ],
          if (controller.mixed) ...<Widget>[
            const Hairline(),
            FoxChoice<CardFilter>(
              options: const <CardFilter, String>{
                CardFilter.all: 'All',
                CardFilter.music: 'Music',
                CardFilter.games: 'Games',
              },
              value: controller.filter,
              onChanged: controller.setFilter,
            ),
            const Hairline(),
            const SizedBox(height: 32),
          ],
          SectionLabel('Saved', trailing: controller.shownCards.length.toString().padLeft(2, '0')),
        ];
        if (controller.cards.isEmpty) {
          rows.add(const Padding(
            padding: EdgeInsets.only(top: FoxSpace.rowV),
            child: BodyText('No cards yet. Find an album or a game to design the first one.'),
          ));
        }
        for (final Album album in controller.shownCards) {
          rows.add(IndexRow(
            lead: CoverThumb(album.coverUrl),
            title: album.title.isEmpty ? 'Untitled' : album.title,
            detail: album.artist.isEmpty ? album.source : '${album.artist} \u00B7 ${album.source}',
            selected: album.link == open,
            onTap: () => onCard(album),
          ));
          rows.add(const Hairline());
        }

        return FoxPage(
          top: FoxTopBar(
            left: const FoxWordmark(),
            right: InkWell(
              onTap: onDevice,
              child: Padding(
                padding: const EdgeInsets.symmetric(horizontal: 4, vertical: 14),
                child: StatusTag(label: tag, color: dot),
              ),
            ),
          ),
          body: ListView(children: rows),
          footer: ActionBar(children: <Widget>[
            FoxButton(label: 'New card', filled: true, onPressed: onNew),
          ]),
        );
      },
    );
  }
}
