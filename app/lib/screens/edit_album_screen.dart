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
  late final TextEditingController _title = TextEditingController(text: widget.album.title);
  late final TextEditingController _artist = TextEditingController(text: widget.album.artist);
  late final TextEditingController _cover = TextEditingController(text: widget.album.coverUrl);
  late final TextEditingController _about = TextEditingController(text: widget.album.about);
  late final TextEditingController _tracks = TextEditingController(text: trackText(widget.album.tracks));

  @override
  void dispose() {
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
      coverUrl: _cover.text.trim(),
      about: _about.text.trim(),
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
    return FoxPage(
      top: const FoxTopBar(left: FoxBack()),
      body: ListView(
        children: <Widget>[
          const Headline('Edit card.'),
          const SectionLabel('Album'),
          _field(_title, 'Album name'),
          const SectionLabel('Artist'),
          _field(_artist, 'Artist'),
          const SectionLabel('Cover image address'),
          _field(_cover, 'https://', small: true, maxLines: 3),
          const SectionLabel('Description, in place of the track list'),
          _field(
            _about,
            made.isEmpty ? 'Empty: the songs are listed' : made,
            small: true,
            maxLines: null,
          ),
          const SectionLabel('Tracks, one per line'),
          _field(_tracks, 'Glass Harbor 3:41', small: true, maxLines: null),
        ],
      ),
      footer: ActionBar(children: <Widget>[
        FoxButton(label: 'Save', filled: true, onPressed: _save),
      ]),
    );
  }
}
