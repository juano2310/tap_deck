import '../model/album.dart';
import 'card_layout.dart';

/// True when the back of the card has a description in place of the full track list: when
/// there are more songs than can be read there, or when somebody wrote one. A playlist gets
/// one as soon as its songs need a second column, where most titles are cut short; an album
/// keeps its list longer.
bool isDescribed(Album album) {
  if (album.isGame) {
    return true;
  }
  final int most = album.kind == 'playlist' ? CardLayout.twoColumnsAbove : CardLayout.maxTracks;
  return album.about.isNotEmpty || album.tracks.length > most;
}

/// The description on the back: what was typed under Edit, or else the generated one.
String describe(Album album) => album.about.isNotEmpty ? album.about : writeAbout(album);

/// A description made from what is known: whose it is, how many songs, how long, and in a
/// playlist who is on it most. Empty when there are no songs to tell about.
String writeAbout(Album album) {
  if (album.isGame) {
    return album.artist.isEmpty ? 'A game.' : 'A game for ${album.artist}.';
  }
  final List<Track> tracks = album.tracks;
  if (tracks.isEmpty) {
    return '';
  }
  final bool playlist = album.kind == 'playlist';
  final StringBuffer text = StringBuffer(playlist ? 'A playlist' : 'An album');
  if (album.artist.isNotEmpty) {
    text.write(' by ${album.artist}');
  }
  text.write(' with ${tracks.length} ${tracks.length == 1 ? 'song' : 'songs'}');

  final Map<String, int> songsBy = <String, int>{};
  for (final Track t in tracks) {
    if (t.artist.isNotEmpty) {
      songsBy[t.artist] = (songsBy[t.artist] ?? 0) + 1;
    }
  }
  if (playlist && songsBy.length > 1 && tracks.every((Track t) => t.artist.isNotEmpty)) {
    text.write(' from ${songsBy.length} artists');
  }
  if (tracks.every((Track t) => t.seconds > 0)) {
    text.write(', ${_span(album.totalSeconds)} of music');
  }
  text.write('.');

  if (playlist && songsBy.length > 1) {
    final List<String> names = songsBy.keys.toList();
    final List<String> most = names.where((String n) => songsBy[n]! >= 3).toList()
      ..sort((String a, String b) {
        final int more = songsBy[b]!.compareTo(songsBy[a]!);
        return more != 0 ? more : names.indexOf(a).compareTo(names.indexOf(b));
      });
    if (most.isNotEmpty) {
      text.write(' Heard most: ${_and(most.take(3).toList())}.');
    }
  }
  return text.toString();
}

/// The [count] most played songs, the most played first. Where it is not known how often
/// songs are played, the first ones of the list.
List<Track> highlights(Album album, int count) {
  final List<Track> tracks = album.tracks;
  final List<int> order = List<int>.generate(tracks.length, (int i) => i)
    ..sort((int a, int b) {
      final int more = tracks[b].rank.compareTo(tracks[a].rank);
      return more != 0 ? more : a.compareTo(b);
    });
  final Set<String> seen = <String>{};
  final List<Track> best = <Track>[];
  for (final int i in order) {
    if (best.length == count) {
      break;
    }
    // The same song twice, live or remastered, counts once.
    final String name = tracks[i].title.toLowerCase().replaceAll(RegExp(r'\s*[(\[].*$'), '');
    if (seen.add('$name/${tracks[i].artist.toLowerCase()}')) {
      best.add(tracks[i]);
    }
  }
  return best;
}

/// "5 h 33 min"
String _span(int seconds) {
  final int minutes = (seconds / 60).round();
  final int h = minutes ~/ 60;
  final int m = minutes % 60;
  if (h == 0) {
    return '$m min';
  }
  return m == 0 ? '$h h' : '$h h $m min';
}

/// "A, B and C"
String _and(List<String> names) {
  if (names.length < 2) {
    return names.join();
  }
  return '${names.sublist(0, names.length - 1).join(', ')} and ${names.last}';
}
