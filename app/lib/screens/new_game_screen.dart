import 'dart:async';

import 'package:flutter/material.dart';

import '../app_controller.dart';
import '../model/album.dart';
import '../services/game_art.dart';
import '../services/zaparoo.dart';
import '../theme/fox_theme.dart';
import '../widgets/fox_pane.dart';
import '../widgets/fox_widgets.dart';
import 'card_screen.dart';

/// Find a game on the MiSTer by name, or type the text for its card. Choosing one opens its card.
class NewGameScreen extends StatefulWidget {
  const NewGameScreen({super.key, required this.controller, required this.choice, this.open});

  final AppController controller;

  /// The choice between music and games, shown at the top.
  final Widget choice;

  /// Makes the link to a MiSTer; tests bring their own.
  final Zaparoo Function(String address)? open;

  @override
  State<NewGameScreen> createState() => _NewGameScreenState();
}

class _NewGameScreenState extends State<NewGameScreen> {
  final TextEditingController _text = TextEditingController();
  late final TextEditingController _address = TextEditingController(text: widget.controller.misterAddress);

  bool _busy = false;
  String? _error;

  /// What the last search found, null before the first.
  List<Game>? _found;

  /// The pictures of the games that were found, by the text for the card.
  final Map<String, String> _art = <String, String>{};

  /// Counts the searches, so that a late answer to an old one is dropped.
  int _asked = 0;

  @override
  void dispose() {
    _text.dispose();
    _address.dispose();
    super.dispose();
  }

  /// A page from an https address may not open a plain connection to the MiSTer.
  bool get _canSearch => !widget.controller.bluetoothOnly;

  bool get _isText => isGameText(_text.text);

  Zaparoo get _mister {
    final String address = widget.controller.misterAddress;
    final Zaparoo Function(String address)? open = widget.open;
    return open != null ? open(address) : Zaparoo(address);
  }

  void _changed(String value) {
    setState(() {
      _asked++;
      _found = null;
      _error = null;
      _busy = false;
    });
  }

  Future<void> _try(Future<void> Function(int turn) work) async {
    final int turn = ++_asked;
    setState(() {
      _busy = true;
      _error = null;
    });
    String? error;
    try {
      await work(turn);
    } on ZaparooException catch (e) {
      error = e.message;
    } catch (_) {
      error = 'The search failed. Check the address and try again.';
    }
    if (mounted && turn == _asked) {
      setState(() {
        _busy = false;
        _error = error;
      });
    }
  }

  Future<void> _go() async {
    FocusManager.instance.primaryFocus?.unfocus();
    if (_isText) {
      await _finish(cardFromText(_text.text));
      return;
    }
    if (!_canSearch) {
      setState(() => _error = 'Type the text for the card, like @SNES/Title.');
      return;
    }
    if (_text.text.trim().isEmpty) {
      return;
    }
    await widget.controller.setMister(_address.text);
    if (!mounted) {
      return;
    }
    if (widget.controller.misterAddress.isEmpty) {
      setState(() => _error = 'Enter the address of the MiSTer first.');
      return;
    }
    await _try((int turn) async {
      final List<Game> found = await _mister.search(_text.text.trim());
      if (mounted && turn == _asked) {
        setState(() => _found = found);
        unawaited(_showArt(found, turn));
      }
    });
  }

  /// Looks for the pictures while the list is already there to choose from.
  Future<void> _showArt(List<Game> found, int turn) async {
    for (final Game game in found) {
      if (_art.containsKey(game.script)) {
        continue;
      }
      final String url = await GameArt.shared.find(game.script);
      if (!mounted || turn != _asked) {
        return;
      }
      if (url.isNotEmpty) {
        setState(() => _art[game.script] = url);
      }
    }
  }

  Future<void> _pick(Game game) {
    return _try((int turn) async {
      String cover = _art[game.script] ?? await GameArt.shared.find(game.script);
      if (cover.isEmpty) {
        cover = await _mister.cover(game);
      }
      if (mounted && turn == _asked) {
        await _finish(game.card(cover: cover));
      }
    });
  }

  Future<void> _finish(Album card) async {
    await widget.controller.saveCard(card);
    if (!mounted) {
      return;
    }
    // Not awaited: this screen is gone, and the future ends only when the card is closed.
    unawaited(Navigator.of(context).pushReplacement(CardScreen.route(widget.controller, card, fresh: true)));
  }

  List<Widget> _results() {
    final List<Game>? found = _found;
    if (found == null || _isText) {
      return const <Widget>[];
    }
    if (found.isEmpty) {
      return const <Widget>[
        BodyText('Nothing found. Try fewer words. New games show up after Zaparoo has updated its media database.'),
      ];
    }
    return <Widget>[
      SectionLabel('Found', trailing: found.length.toString().padLeft(2, '0')),
      for (int i = 0; i < found.length; i++) ...<Widget>[
        IndexRow(
          lead: CoverThumb(_art[found[i].script] ?? ''),
          title: found[i].title,
          detail: <String>[found[i].system, if (found[i].version.isNotEmpty) found[i].version].join(' \u00B7 '),
          onTap: _busy ? null : () => _pick(found[i]),
        ),
        const Hairline(),
      ],
    ];
  }

  @override
  Widget build(BuildContext context) {
    final String? error = _error;
    return FoxPage(
      top: FoxTopBar(left: const FoxBack(), busy: _busy),
      body: ListView(
        keyboardDismissBehavior: ScrollViewKeyboardDismissBehavior.onDrag,
        children: <Widget>[
          const Headline('New card.'),
          const SectionLabel('For'),
          widget.choice,
          const Hairline(),
          if (_canSearch) ...<Widget>[
            const SizedBox(height: 32),
            const SectionLabel('MiSTer address'),
            Padding(
              padding: const EdgeInsets.fromLTRB(FoxSpace.page, 18, FoxSpace.page, 18),
              child: FoxField(controller: _address, hint: 'mister.local', small: true, onSubmitted: (String v) => _go()),
            ),
            const SectionLabel('Game'),
          ],
          Padding(
            padding: const EdgeInsets.fromLTRB(FoxSpace.page, 24, FoxSpace.page, 32),
            child: FoxField(
              controller: _text,
              hint: _canSearch ? 'Name, or @SNES/Title' : '@SNES/Title',
              action: TextInputAction.search,
              onChanged: _changed,
              onSubmitted: (String value) => _go(),
            ),
          ),
          if (!_canSearch)
            const BodyText('Games can be searched in the phone app. A web page may not connect to the MiSTer.'),
          if (error != null) AlertStrip(message: error, onDismiss: () => setState(() => _error = null)),
          ..._results(),
        ],
      ),
      footer: ActionBar(children: <Widget>[
        FoxButton(label: _isText || !_canSearch ? 'Make card' : 'Find', filled: true, onPressed: _busy ? null : _go),
      ]),
    );
  }
}
