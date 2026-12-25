import '../model/album.dart';

/// A share link taken apart. The device firmware does the same in sharelink.cpp; the two
/// have to agree on what counts as a playable link.
class ShareLink {
  const ShareLink({required this.service, required this.kind, required this.id, this.country = 'us'});

  final MusicService service;

  /// album, playlist, track, show, episode; Apple Music uses song for one track.
  final String kind;
  final String id;

  /// Apple Music storefront from the link, used for the catalogue lookup.
  final String country;
}

final RegExp _apple = RegExp(r'music\.apple\.com/(?:([a-z]{2})/)?(album|song|playlist)/(?:[^/?#]+/)?([^/?#]+)');
final RegExp _appleSong = RegExp(r'[?&]i=(\d+)');
final RegExp _spotify = RegExp(r'spotify.*[:/](album|episode|playlist|show|track)[:/](\w+)');
final RegExp _tidal = RegExp(r'tidal.*[:/](album|track|playlist)[:/]([\w-]+)');
final RegExp _deezer = RegExp(r'deezer.*[:/](album|track|playlist)[:/]([\w-]+)');
final RegExp _digits = RegExp(r'^\d+$');

/// Returns null when the text is not a link the speakers can play.
ShareLink? parseShareLink(String text) {
  final String link = text.trim();
  RegExpMatch? m = _apple.firstMatch(link);
  if (m != null) {
    final String country = m.group(1) ?? 'us';
    final String kind = m.group(2)!;
    final String id = m.group(3)!;
    if (kind == 'playlist') {
      if (id.startsWith('pl.')) {
        return ShareLink(service: MusicService.appleMusic, kind: 'playlist', id: id, country: country);
      }
    } else if (_digits.hasMatch(id)) {
      final RegExpMatch? song = kind == 'album' ? _appleSong.firstMatch(link) : null;
      if (song != null) {
        return ShareLink(service: MusicService.appleMusic, kind: 'song', id: song.group(1)!, country: country);
      }
      return ShareLink(service: MusicService.appleMusic, kind: kind, id: id, country: country);
    }
  }
  m = _spotify.firstMatch(link);
  if (m != null) {
    return ShareLink(service: MusicService.spotify, kind: m.group(1)!, id: m.group(2)!);
  }
  m = _tidal.firstMatch(link);
  if (m != null) {
    return ShareLink(service: MusicService.tidal, kind: m.group(1)!, id: m.group(2)!);
  }
  m = _deezer.firstMatch(link);
  if (m != null) {
    return ShareLink(service: MusicService.deezer, kind: m.group(1)!, id: m.group(2)!);
  }
  return null;
}
