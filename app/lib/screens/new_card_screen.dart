import 'dart:async';

import 'package:flutter/material.dart';
import 'package:flutter/services.dart';
import 'package:url_launcher/url_launcher.dart';

import '../app_controller.dart';
import '../model/album.dart';
import '../services/album_lookup.dart';
import '../services/link_parser.dart';
import '../services/zaparoo.dart';
import '../theme/fox_theme.dart';
import '../widgets/fox_pane.dart';
import '../widgets/fox_widgets.dart';
import 'card_screen.dart';
import 'link_screen.dart';
import 'new_game_screen.dart';

/// Find an album or a playlist by name, or paste its share link. Choosing one opens its card.
class NewCardScreen extends StatefulWidget {
  const NewCardScreen({super.key, required this.controller, this.lookup, this.openMister});

  final AppController controller;

  /// Tests pass a lookup with a scripted network.
  final AlbumLookup? lookup;

  /// Tests pass a MiSTer of their own.
  final Zaparoo Function(String address)? openMister;

  @override
  State<NewCardScreen> createState() => _NewCardScreenState();
}

class _NewCardScreenState extends State<NewCardScreen> {
  final TextEditingController _text = TextEditingController();
  late final AlbumLookup _lookup = widget.lookup ??
      AlbumLookup(country: AlbumLookup.store(WidgetsBinding.instance.platformDispatcher.locale.countryCode));

  /// A card for a game. It starts with that on a device that is only for games, and when the list
  /// shows games.
  late bool _game =
      widget.controller.deck?.use == 'games' || widget.controller.filter == CardFilter.games;

  String _kind = 'album';
  bool _busy = false;
  String? _error;

  /// What the last search found, null before the first.
  List<Found>? _found;

  /// A card made from a pasted link whose songs are not known: the list then asks which
  /// album it is.
  Album? _pending;

  /// Searches a moment after the typing stops.
  Timer? _typing;

  /// Counts the searches, so that a late answer to an old one is dropped.
  int _asked = 0;

  /// The text field, to move the list so that what was found starts under it.
  final GlobalKey _field = GlobalKey();

  @override
  void dispose() {
    _typing?.cancel();
    _text.dispose();
    super.dispose();
  }

  MusicService get _service => widget.controller.service;

  bool get _isLink => _text.text.contains('://') || parseShareLink(_text.text) != null;

  bool get _canSearch => AlbumLookup.canSearch(_service, _kind);

  void _changed(String value) {
    _typing?.cancel();
    // With the keyboard on the screen there is no room to show what is found, and Apple
    // answers some twenty questions a minute: there the search waits for Find.
    final bool keyboard = MediaQuery.viewInsetsOf(context).bottom > 0;
    if (!keyboard && _canSearch && !_isLink && value.trim().length > 2) {
      _typing = Timer(const Duration(milliseconds: 700), _search);
    }
    setState(() {
      _asked++;
      _found = null;
      _pending = null;
      _error = null;
      _busy = false;
    });
  }

  /// Another service or kind: what was found no longer counts, so look again.
  void _again() {
    _changed(_text.text);
  }

  Future<void> _paste() async {
    final ClipboardData? data = await Clipboard.getData(Clipboard.kTextPlain);
    final String? text = data?.text;
    if (text == null || !mounted) {
      return;
    }
    _text.text = text.trim();
    _changed(_text.text);
    if (_isLink) {
      _hideKeyboard();
      await _useLink();
    }
  }

  /// The keyboard would cover what is found.
  void _hideKeyboard() => FocusManager.instance.primaryFocus?.unfocus();

  /// Moves the list up so that what was found starts right under the text field.
  void _showFound() {
    WidgetsBinding.instance.addPostFrameCallback((Duration time) {
      final BuildContext? field = _field.currentContext;
      if (field != null && _found != null) {
        unawaited(
          Scrollable.ensureVisible(field, duration: const Duration(milliseconds: 200), curve: Curves.easeOut),
        );
      }
    });
  }

  Future<void> _go() async {
    _typing?.cancel();
    _hideKeyboard();
    if (_text.text.trim().isEmpty && _canSearch) {
      return;
    }
    if (_isLink) {
      await _useLink();
    } else if (_canSearch) {
      await _search();
      _showFound();
    } else {
      await _openPage();
    }
  }

  Future<void> _openPage() async {
    try {
      await launchUrl(
        AlbumLookup.searchPage(_service, _kind, _text.text),
        mode: LaunchMode.externalApplication,
      );
    } catch (_) {
      if (mounted) {
        setState(() => _error = '${_service.label} could not be opened from here.');
      }
    }
  }

  /// Runs [work] with the progress line on, and shows what goes wrong.
  Future<void> _try(Future<void> Function(int turn) work) async {
    final int turn = ++_asked;
    setState(() {
      _busy = true;
      _error = null;
    });
    String? error;
    try {
      await work(turn);
    } on LookupException catch (e) {
      error = e.message;
    } catch (_) {
      error = 'The search failed. Check the connection and try again.';
    }
    if (mounted && turn == _asked) {
      setState(() {
        _busy = false;
        _error = error;
      });
    }
  }

  Future<void> _search() {
    return _try((int turn) async {
      final List<Found> found = await _lookup.search(_text.text.trim(), service: _service, kind: _kind);
      if (mounted && turn == _asked) {
        setState(() => _found = found);
      }
    });
  }

  Future<void> _useLink() {
    return _try((int turn) async {
      final Album album = await _lookup.find(_text.text);
      if (!mounted || turn != _asked) {
        return;
      }
      if (album.kind == 'album' && album.title.isNotEmpty && album.tracks.isEmpty) {
        // The name is known and the songs are not: another catalogue has them.
        List<Found> same = <Found>[];
        try {
          same = await _lookup.search(album.title, service: MusicService.appleMusic);
        } catch (_) {
          // Then the songs are typed in.
        }
        if (!mounted || turn != _asked) {
          return;
        }
        if (same.isNotEmpty) {
          setState(() {
            _pending = album;
            _found = same;
          });
          return;
        }
      }
      await _finish(album);
    });
  }

  Future<void> _pick(Found found) {
    final Album? pending = _pending;
    _hideKeyboard();
    return _try((int turn) async {
      final Album album = await _lookup.open(found);
      if (!mounted || turn != _asked) {
        return;
      }
      if (pending != null) {
        await _finish(pending.copyWith(
          title: album.title,
          artist: album.artist,
          tracks: album.tracks,
          coverUrl: album.coverUrl,
        ));
        return;
      }
      final MusicService service = _service;
      if (service == found.source) {
        await _finish(album);
        return;
      }
      String? link = await _lookup.linkFor(album, service);
      final bool looked = link != null;
      if (!mounted || turn != _asked) {
        return;
      }
      if (!looked) {
        setState(() => _busy = false);
      }
      link ??= await Navigator.of(context).push(FoxFadeRoute<String>(LinkScreen(album: album, service: service)));
      if (link == null || !mounted || turn != _asked) {
        return;
      }
      await _finish(
        album.copyWith(link: link, service: service),
        note: looked ? 'The ${service.label} link comes from MusicBrainz. Play it once before you program the card.' : null,
      );
    });
  }

  Future<void> _finish(Album album, {String? note}) async {
    await widget.controller.saveCard(album);
    if (!mounted) {
      return;
    }
    // Not awaited: this screen is gone, and the future ends only when the card is closed.
    unawaited(
      Navigator.of(context).pushReplacement(CardScreen.route(widget.controller, album, fresh: true, note: note)),
    );
  }

  Widget _choice() {
    return FoxChoice<bool>(
      options: const <bool, String>{false: 'Music', true: 'Game'},
      value: _game,
      onChanged: (bool game) {
        _typing?.cancel();
        setState(() {
          _asked++;
          _busy = false;
          _game = game;
        });
      },
    );
  }

  List<Widget> _results() {
    final List<Found>? found = _found;
    final Album? pending = _pending;
    if (_isLink && pending == null) {
      return const <Widget>[];
    }
    if (!_canSearch && pending == null) {
      final String name = _service.label;
      return <Widget>[
        SectionLabel(name),
        IndexRow(index: 1, title: 'Search on $name', detail: 'Then Share, Copy link, and paste it here', onTap: _openPage),
        const Hairline(),
        const Padding(
          padding: EdgeInsets.only(top: FoxSpace.rowV),
          child: BodyText('Playlists can be searched here on Deezer only. The others want an account for that.'),
        ),
      ];
    }
    if (found == null) {
      return const <Widget>[];
    }
    if (found.isEmpty) {
      return const <Widget>[BodyText('Nothing found. Try fewer words, or paste a share link.')];
    }
    return <Widget>[
      SectionLabel(
        pending == null ? 'Found' : 'Which one is it?',
        trailing: found.length.toString().padLeft(2, '0'),
      ),
      for (final Found f in found) ...<Widget>[
        FoundRow(found: f, onTap: _busy ? null : () => _pick(f)),
        const Hairline(),
      ],
      if (pending != null) ...<Widget>[
        IndexRow(
          index: found.length + 1,
          title: 'None of these',
          detail: 'Type the songs in under Edit',
          onTap: _busy ? null : () => _finish(pending),
        ),
        const Hairline(),
      ],
    ];
  }

  @override
  Widget build(BuildContext context) {
    if (_game) {
      return NewGameScreen(controller: widget.controller, choice: _choice(), open: widget.openMister);
    }
    final String? error = _error;
    final String action = _isLink ? 'Use link' : (_canSearch ? 'Find' : 'Open ${_service.label}');
    return FoxPage(
      top: FoxTopBar(left: const FoxBack(), busy: _busy),
      body: ListView(
        // Moving the list puts the keyboard away.
        keyboardDismissBehavior: ScrollViewKeyboardDismissBehavior.onDrag,
        children: <Widget>[
          const Headline('New card.'),
          const SectionLabel('For'),
          _choice(),
          const Hairline(),
          const SizedBox(height: 32),
          const SectionLabel('Play it from'),
          FoxChoice<MusicService>(
            options: <MusicService, String>{for (final MusicService s in MusicService.values) s: s.label},
            value: _service,
            onChanged: (MusicService s) {
              widget.controller.setService(s);
              _again();
            },
          ),
          const Hairline(),
          FoxChoice<String>(
            options: const <String, String>{'album': 'Albums', 'playlist': 'Playlists'},
            value: _kind,
            onChanged: (String kind) {
              _kind = kind;
              _again();
            },
          ),
          const Hairline(),
          Padding(
            key: _field,
            padding: const EdgeInsets.fromLTRB(24, 32, 24, 32),
            child: FoxField(
              controller: _text,
              hint: _kind == 'album' ? 'Album, artist or link' : 'Playlist or link',
              action: TextInputAction.search,
              onChanged: _changed,
              onSubmitted: (String value) => _go(),
            ),
          ),
          if (error != null) AlertStrip(message: error, onDismiss: () => setState(() => _error = null)),
          ..._results(),
        ],
      ),
      footer: ActionBar(children: <Widget>[
        FoxButton(label: 'Paste', onPressed: _busy ? null : _paste),
        FoxButton(label: action, filled: true, onPressed: _busy ? null : _go),
      ]),
    );
  }
}

/// One line of a search: the cover, the name, who made it, how long it is.
class FoundRow extends StatelessWidget {
  const FoundRow({super.key, required this.found, this.onTap});

  final Found found;
  final VoidCallback? onTap;

  @override
  Widget build(BuildContext context) {
    final String detail = <String>[
      if (found.year.isNotEmpty) found.year,
      if (found.count > 0) found.count == 1 ? '1 track' : '${found.count} tracks',
    ].join(' \u00B7 ');
    return InkWell(
      onTap: onTap,
      child: Padding(
        padding: const EdgeInsets.symmetric(horizontal: FoxSpace.page, vertical: 12),
        child: Row(
          children: <Widget>[
            CoverThumb(found.coverUrl),
            const SizedBox(width: 18),
            Expanded(
              child: Column(
                crossAxisAlignment: CrossAxisAlignment.start,
                children: <Widget>[
                  Text(found.title, style: FoxText.row, maxLines: 2, overflow: TextOverflow.ellipsis),
                  if (found.artist.isNotEmpty) const SizedBox(height: 4),
                  if (found.artist.isNotEmpty) FoxLabel(found.artist, color: FoxColors.text),
                  if (detail.isNotEmpty) const SizedBox(height: 4),
                  if (detail.isNotEmpty) FoxLabel(detail),
                ],
              ),
            ),
            const SizedBox(width: 12),
            Text('\u2192', style: FoxText.row.copyWith(color: FoxColors.muted)),
          ],
        ),
      ),
    );
  }
}
