import 'package:flutter/material.dart';
import 'package:flutter/services.dart';
import 'package:url_launcher/url_launcher.dart';

import '../model/album.dart';
import '../services/album_lookup.dart';
import '../services/link_parser.dart';
import '../widgets/fox_pane.dart';
import '../widgets/fox_widgets.dart';

/// Asks for the share link of an album whose link could not be found.
/// Pops with the link, or with nothing when left by Back.
class LinkScreen extends StatefulWidget {
  const LinkScreen({super.key, required this.album, required this.service});

  final Album album;

  /// Where the card is to play from.
  final MusicService service;

  @override
  State<LinkScreen> createState() => _LinkScreenState();
}

class _LinkScreenState extends State<LinkScreen> {
  final TextEditingController _link = TextEditingController();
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

  Future<void> _look() async {
    final Uri page = AlbumLookup.searchPage(widget.service, 'album', '${widget.album.title} ${widget.album.artist}');
    try {
      await launchUrl(page, mode: LaunchMode.externalApplication);
    } catch (_) {
      if (mounted) {
        setState(() => _error = '${widget.service.label} could not be opened from here.');
      }
    }
  }

  void _done() {
    final String text = _link.text.trim();
    final ShareLink? link = parseShareLink(text);
    if (link == null || link.service != widget.service || link.kind != 'album') {
      setState(() => _error = 'That is not a link to an album on ${widget.service.label}.');
      return;
    }
    Navigator.of(context).pop(text);
  }

  @override
  Widget build(BuildContext context) {
    final String? error = _error;
    final String name = widget.service.label;
    return FoxPage(
      top: const FoxTopBar(left: FoxBack()),
      body: ListView(
        children: <Widget>[
          const Headline('One link.'),
          BodyText(
            'The design is ready. The card still needs the link to "${widget.album.title}" on $name, '
            'and that could not be found from here.',
          ),
          SectionLabel(name),
          IndexRow(
            index: 1,
            title: 'Find it on $name',
            detail: 'Then Share, Copy link',
            onTap: _look,
          ),
          const Hairline(),
          const SizedBox(height: 32),
          const SectionLabel('Link'),
          Padding(
            padding: const EdgeInsets.fromLTRB(24, 18, 24, 18),
            child: FoxField(
              controller: _link,
              hint: 'https://',
              small: true,
              maxLines: 3,
              onSubmitted: (String value) => _done(),
            ),
          ),
          if (error != null) AlertStrip(message: error, onDismiss: () => setState(() => _error = null)),
        ],
      ),
      footer: ActionBar(children: <Widget>[
        FoxButton(label: 'Paste', onPressed: _paste),
        FoxButton(label: 'Make card', filled: true, onPressed: _done),
      ]),
    );
  }
}
