import 'package:flutter/material.dart';
import 'package:flutter/services.dart';

import '../app_controller.dart';
import '../model/album.dart';
import '../services/album_lookup.dart';
import '../widgets/fox_widgets.dart';
import 'card_screen.dart';

/// Paste a share link, find the album.
class NewCardScreen extends StatefulWidget {
  const NewCardScreen({super.key, required this.controller, this.lookup});

  final AppController controller;

  /// Tests pass a lookup with a scripted network.
  final AlbumLookup? lookup;

  @override
  State<NewCardScreen> createState() => _NewCardScreenState();
}

class _NewCardScreenState extends State<NewCardScreen> {
  final TextEditingController _link = TextEditingController();
  late final AlbumLookup _lookup = widget.lookup ?? AlbumLookup();
  bool _busy = false;
  String? _error;

  @override
  void dispose() {
    _link.dispose();
    super.dispose();
  }

  Future<void> _paste() async {
    final ClipboardData? data = await Clipboard.getData(Clipboard.kTextPlain);
    final String? text = data?.text;
    if (text != null && mounted) {
      setState(() => _link.text = text.trim());
    }
  }

  Future<void> _find() async {
    setState(() {
      _busy = true;
      _error = null;
    });
    try {
      final Album album = await _lookup.find(_link.text);
      await widget.controller.saveCard(album);
      if (!mounted) {
        return;
      }
      await Navigator.of(context).pushReplacement(
        FoxFadeRoute<void>(CardScreen(controller: widget.controller, album: album, fresh: true)),
      );
    } on LookupException catch (e) {
      if (mounted) {
        setState(() => _error = e.message);
      }
    } catch (_) {
      if (mounted) {
        setState(() => _error = 'The lookup failed. Check the connection and try again.');
      }
    }
    if (mounted) {
      setState(() => _busy = false);
    }
  }

  @override
  Widget build(BuildContext context) {
    final String? error = _error;
    return FoxPage(
      top: FoxTopBar(
        left: Align(
          alignment: Alignment.centerLeft,
          child: FoxTextAction(label: 'Back', onTap: () => Navigator.of(context).pop()),
        ),
        busy: _busy,
      ),
      body: ListView(
        children: <Widget>[
          const Headline('New card.'),
          const BodyText('Paste the share link of an album from Spotify or Apple Music.'),
          const SectionLabel('Link'),
          Padding(
            padding: const EdgeInsets.fromLTRB(24, 18, 24, 18),
            child: FoxField(
              controller: _link,
              hint: 'https://',
              small: true,
              maxLines: 3,
              onSubmitted: (String value) => _find(),
            ),
          ),
          if (error != null) AlertStrip(message: error, onDismiss: () => setState(() => _error = null)),
        ],
      ),
      footer: ActionBar(children: <Widget>[
        FoxButton(label: 'Paste', onPressed: _busy ? null : _paste),
        FoxButton(label: 'Find album', filled: true, onPressed: _busy ? null : _find),
      ]),
    );
  }
}
