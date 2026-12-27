import 'package:flutter/material.dart';

import '../card/card_about.dart';
import '../model/album.dart';
import '../services/album_lookup.dart';
import '../widgets/fox_pane.dart';
import '../widgets/fox_widgets.dart';

/// Change what is printed: name, artist, cover address, description and the track list.
/// Pops with the edited album, or with nothing when left by Back.
class EditAlbumScreen extends StatefulWidget {
  const EditAlbumScreen({super.key, required this.album});

  final Album album;

  @override
  State<EditAlbumScreen> createState() => _EditAlbumScreenState();
}

class _EditAlbumScreenState extends State<EditAlbumScreen> {
  /// The picture came from the MiSTer and is kept with the card: there is no address to show.
  bool get _kept => widget.album.coverUrl.startsWith('data:');

  late final TextEditingController _title = TextEditingController(text: widget.album.title);
  late final TextEditingController _artist = TextEditingController(text: widget.album.artist);
  late final TextEditingController _cover = TextEditingController(text: _kept ? '' : widget.album.coverUrl);
  late final TextEditingController _about = TextEditingController(text: widget.album.about);
  late final TextEditingController _tracks = TextEditingController(text: trackText(widget.album.tracks));

  late final TextEditingController _snap = TextEditingController(text: widget.album.snapUrl);
  late final TextEditingController _facts = TextEditingController(
    text: widget.album.facts.entries.map((MapEntry<String, String> f) => '${f.key}: ${f.value}').join('\n'),
  );

  /// "Genre: Platform", one per line.
  Map<String, String> _readFacts() {
    final Map<String, String> facts = <String, String>{};
    for (final String line in _facts.text.split('\n')) {
      final int colon = line.indexOf(':');
      if (colon > 0 && line.substring(colon + 1).trim().isNotEmpty) {
        facts[line.substring(0, colon).trim()] = line.substring(colon + 1).trim();
      }
    }
    return facts;
  }

  @override
  void dispose() {
    _snap.dispose();
    _facts.dispose();
    _title.dispose();
    _artist.dispose();
    _cover.dispose();
    _about.dispose();
    _tracks.dispose();
    super.dispose();
  }

  void _save() {
    Navigator.of(context).pop(widget.album.copyWith(
      title: _title.text.trim(),
      artist: _artist.text.trim(),
      coverUrl: _kept && _cover.text.trim().isEmpty ? widget.album.coverUrl : _cover.text.trim(),
      about: _about.text.trim(),
      snapUrl: _snap.text.trim(),
      facts: _readFacts(),
      tracks: keepDetails(parseTrackText(_tracks.text), widget.album.tracks),
    ));
  }

  Widget _field(TextEditingController controller, String hint, {int? maxLines = 1, bool small = false}) {
    return Padding(
      padding: const EdgeInsets.fromLTRB(24, 18, 24, 18),
      child: FoxField(controller: controller, hint: hint, maxLines: maxLines, small: small),
    );
  }

  @override
  Widget build(BuildContext context) {
    // What is printed while the description is left empty.
    final String made = isDescribed(widget.album) ? writeAbout(widget.album) : '';
    final bool game = widget.album.isGame;
    return FoxPage(
      top: const FoxTopBar(left: FoxBack()),
      body: ListView(
        children: <Widget>[
          const Headline('Edit card.'),
          SectionLabel(game ? 'Game' : 'Album'),
          _field(_title, game ? 'Name of the game' : 'Album name'),
          SectionLabel(game ? 'System' : 'Artist'),
          _field(_artist, game ? 'System' : 'Artist'),
          const SectionLabel('Cover image address'),
          _field(_cover, _kept ? 'Empty: the picture from the MiSTer' : 'https://', small: true, maxLines: 3),
          if (game) const SectionLabel('Screenshot address, for the back'),
          if (game) _field(_snap, 'https://', small: true, maxLines: 3),
          if (game) const SectionLabel('Facts, one per line'),
          if (game) _field(_facts, 'Genre: Platform', small: true, maxLines: null),
          SectionLabel(game ? 'Note: controls, a tip, a code' : 'Description, in place of the track list'),
          _field(
            _about,
            game ? 'B jump, Y run' : (made.isEmpty ? 'Empty: the songs are listed' : made),
            small: true,
            maxLines: null,
          ),
          if (!game) const SectionLabel('Tracks, one per line'),
          if (!game) _field(_tracks, 'Glass Harbor 3:41', small: true, maxLines: null),
        ],
      ),
      footer: ActionBar(children: <Widget>[
        FoxButton(label: 'Save', filled: true, onPressed: _save),
      ]),
    );
  }
}
