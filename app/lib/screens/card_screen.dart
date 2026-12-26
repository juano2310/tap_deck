import 'dart:typed_data';
import 'dart:ui' as ui;

import 'package:flutter/material.dart';
import 'package:flutter/services.dart';
import 'package:share_plus/share_plus.dart';

import '../app_controller.dart';
import '../card/card_layout.dart';
import '../card/card_painter.dart';
import '../model/album.dart';
import '../services/album_lookup.dart';
import '../services/deck_client.dart';
import '../theme/fox_theme.dart';
import '../widgets/fox_pane.dart';
import '../widgets/fox_widgets.dart';
import 'edit_album_screen.dart';
import 'program_screen.dart';

/// One card: both sides as they will print, and what can be done with it.
class CardScreen extends StatefulWidget {
  const CardScreen({super.key, required this.controller, required this.album, this.fresh = false, this.note});

  final AppController controller;
  final Album album;

  /// True right after the album was looked up.
  final bool fresh;

  /// Something to know about a fresh card.
  final String? note;

  /// The name of the route to a card. Its argument is the album's link, which is how the
  /// card list knows which card is open beside it.
  static const String routeName = 'card';

  static Route<void> route(AppController controller, Album album, {bool fresh = false, String? note}) {
    return FoxFadeRoute<void>(
      CardScreen(controller: controller, album: album, fresh: fresh, note: note),
      settings: RouteSettings(name: routeName, arguments: album.link),
    );
  }

  @override
  State<CardScreen> createState() => _CardScreenState();
}

class _CardScreenState extends State<CardScreen> {
  late Album _album = widget.album;
  ui.Image? _cover;
  ui.Image? _logo;
  bool _busy = false;
  String? _error;
  String? _note;

  @override
  void initState() {
    super.initState();
    _loadCover();
    _loadLogo();
    _note = widget.note;
    if (widget.fresh && _album.tracks.isEmpty) {
      _note = _album.title.isEmpty
          ? 'The link works, but nothing was found out about it. Add the name and the songs under Edit.'
          : 'The track list was not found. Add it under Edit.';
    }
  }

  Future<void> _loadCover() async {
    final String url = _album.coverUrl;
    if (url.isEmpty) {
      setState(() => _cover = null);
      return;
    }
    try {
      final Uint8List bytes = await AlbumLookup().cover(url);
      final ui.Image image = await decodeImage(bytes);
      if (mounted) {
        setState(() => _cover = image);
      }
    } catch (_) {
      if (mounted) {
        setState(() {
          _cover = null;
          _error = 'The cover could not be loaded. Set another image address under Edit.';
        });
      }
    }
  }

  /// The service logo is optional: without the file the service's name is printed.
  Future<void> _loadLogo() async {
    final String asset = _album.service.logoAsset(_album.ground);
    try {
      final ByteData data = await rootBundle.load(asset);
      final ui.Image image = await decodeImage(data.buffer.asUint8List());
      if (mounted && asset == _album.service.logoAsset(_album.ground)) {
        setState(() => _logo = image);
      }
    } catch (_) {
      // No logo file installed.
    }
  }

  CardArt get _art => CardArt(album: _album, cover: _cover, logo: _logo);

  String _fileName(String side) {
    final String base = _album.title.replaceAll(RegExp(r'[^A-Za-z0-9 _-]'), '').trim();
    return '${base.isEmpty ? 'card' : base} $side.png';
  }

  Future<void> _export() async {
    setState(() {
      _busy = true;
      _error = null;
    });
    try {
      final Uint8List front = await renderCardPng(_art, CardSide.front);
      final Uint8List back = await renderCardPng(_art, CardSide.back);
      await SharePlus.instance.share(ShareParams(
        files: <XFile>[
          XFile.fromData(front, mimeType: 'image/png'),
          XFile.fromData(back, mimeType: 'image/png'),
        ],
        fileNameOverrides: <String>[_fileName('front'), _fileName('back')],
      ));
    } catch (_) {
      if (mounted) {
        setState(() => _error = 'The files could not be made.');
      }
    }
    if (mounted) {
      setState(() => _busy = false);
    }
  }

  Future<void> _edit() async {
    final Album? edited = await Navigator.of(context).push(FoxFadeRoute<Album>(EditAlbumScreen(album: _album)));
    if (edited == null || !mounted) {
      return;
    }
    final bool coverChanged = edited.coverUrl != _album.coverUrl;
    setState(() {
      _album = edited;
      _note = null;
    });
    await widget.controller.saveCard(edited);
    if (coverChanged) {
      await _loadCover();
    }
  }

  /// Black, white, clear, and round again. The choice is kept with the card.
  Future<void> _nextGround() async {
    final CardGround next = CardGround.values[(_album.ground.index + 1) % CardGround.values.length];
    setState(() {
      _album = _album.copyWith(ground: next);
      _logo = null;
    });
    _loadLogo();
    await widget.controller.saveCard(_album);
  }

  Future<void> _playNow() async {
    setState(() {
      _busy = true;
      _error = null;
    });
    try {
      await widget.controller.client.play(_album.link);
      if (mounted) {
        setState(() => _note = 'Starting on the speakers.');
      }
    } on DeckException catch (e) {
      if (mounted) {
        setState(() => _error = e.message);
      }
    }
    if (mounted) {
      setState(() => _busy = false);
    }
  }

  Future<void> _remove() async {
    await widget.controller.removeCard(_album);
    if (mounted) {
      Navigator.of(context).pop();
    }
  }

  Widget _side(CardSide side, String label) {
    return Expanded(
      child: Column(
        crossAxisAlignment: CrossAxisAlignment.start,
        children: <Widget>[
          AspectRatio(
            aspectRatio: CardLayout.width / CardLayout.height,
            child: DecoratedBox(
              // A hairline so a card on a black ground still has an edge on screen.
              decoration: BoxDecoration(border: Border.all(color: FoxColors.line, width: 1)),
              child: CustomPaint(painter: CardPainter(_art, side)),
            ),
          ),
          const SizedBox(height: 10),
          FoxLabel(label),
        ],
      ),
    );
  }

  @override
  Widget build(BuildContext context) {
    final String? error = _error;
    final String? note = _note;
    final String room = widget.controller.deck?.roomName ?? '';
    return FoxPage(
      measure: double.infinity,
      top: FoxTopBar(
        left: const FoxBack(),
        right: FoxTextAction(label: 'Edit', onTap: _edit),
        busy: _busy,
      ),
      body: LayoutBuilder(
        builder: (BuildContext context, BoxConstraints box) => FoxColumns(
          // The artwork stands beside the rows when there is the width for it, and sooner
          // when the pane is too low to show both one under the other.
          breakAt: box.maxHeight < 900 ? 700 : 880,
          leadShare: 0.55,
          leadMax: 520 + 2 * FoxSpace.page,
          lead: <Widget>[
            Padding(
              padding: const EdgeInsets.fromLTRB(FoxSpace.page, 32, FoxSpace.page, 32),
              child: Row(
                crossAxisAlignment: CrossAxisAlignment.start,
                children: <Widget>[
                  _side(CardSide.front, 'Front'),
                  const SizedBox(width: 12),
                  _side(CardSide.back, 'Back'),
                ],
              ),
            ),
          ],
          sideTop: const SizedBox(height: 32),
          side: <Widget>[
            if (note != null) BodyText(note),
            const SectionLabel('Card', trailing: '54 \u00D7 85.6 mm'),
            IndexRow(
              index: 1,
              title: 'Program a card',
              detail: '${_album.service.label} ${_album.kind}',
              onTap: () => Navigator.of(context).push(
                FoxFadeRoute<void>(ProgramScreen(controller: widget.controller, album: _album)),
              ),
            ),
            const Hairline(),
            IndexRow(
              index: 2,
              title: 'Save print files',
              detail: 'Front and back \u00B7 PNG \u00B7 ${CardLayout.dpi} dpi',
              onTap: _busy ? null : _export,
            ),
            const Hairline(),
            IndexRow(
              index: 3,
              title: 'Background',
              detail: switch (_album.ground) {
                CardGround.black => 'Light text on printed black',
                CardGround.white => 'Dark text on white',
                CardGround.clear => 'Nothing printed, for black cards',
              },
              trailing: switch (_album.ground) {
                CardGround.black => 'Black',
                CardGround.white => 'White',
                CardGround.clear => 'Clear',
              },
              onTap: _busy ? null : _nextGround,
            ),
            const Hairline(),
            IndexRow(
              index: 4,
              title: 'Play now',
              detail: room.isEmpty ? 'No room chosen on the device' : room,
              onTap: _busy ? null : _playNow,
            ),
            const Hairline(),
            IndexRow(index: 5, title: 'Remove', detail: 'Forget this card', onTap: _remove),
            const Hairline(),
            if (error != null) AlertStrip(message: error, onDismiss: () => setState(() => _error = null)),
          ],
        ),
      ),
    );
  }
}
