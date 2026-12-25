/// A streaming service a card can point at.
enum MusicService { spotify, appleMusic, tidal, deezer }

extension MusicServiceInfo on MusicService {
  String get label => switch (this) {
        MusicService.spotify => 'Spotify',
        MusicService.appleMusic => 'Apple Music',
        MusicService.tidal => 'Tidal',
        MusicService.deezer => 'Deezer',
      };

  /// Where the optional logo file for the card front lives.
  String get logoAsset => switch (this) {
        MusicService.spotify => 'assets/brands/spotify.png',
        MusicService.appleMusic => 'assets/brands/apple_music.png',
        MusicService.tidal => 'assets/brands/tidal.png',
        MusicService.deezer => 'assets/brands/deezer.png',
      };
}

class Track {
  const Track({required this.title, this.seconds = 0});

  final String title;

  /// 0 when the length is not known.
  final int seconds;

  Map<String, Object?> toJson() => <String, Object?>{'title': title, 'seconds': seconds};

  static Track fromJson(Map<String, Object?> json) {
    return Track(title: (json['title'] as String?) ?? '', seconds: (json['seconds'] as num?)?.toInt() ?? 0);
  }
}

/// What one card holds: the link the speakers play, and what gets printed.
class Album {
  const Album({
    required this.link,
    required this.service,
    required this.kind,
    required this.title,
    required this.artist,
    required this.tracks,
    this.coverUrl = '',
  });

  /// The share link written to the card.
  final String link;
  final MusicService service;

  /// album, playlist, track...
  final String kind;
  final String title;
  final String artist;
  final List<Track> tracks;
  final String coverUrl;

  int get totalSeconds => tracks.fold<int>(0, (int sum, Track t) => sum + t.seconds);

  Album copyWith({String? title, String? artist, List<Track>? tracks, String? coverUrl}) {
    return Album(
      link: link,
      service: service,
      kind: kind,
      title: title ?? this.title,
      artist: artist ?? this.artist,
      tracks: tracks ?? this.tracks,
      coverUrl: coverUrl ?? this.coverUrl,
    );
  }

  Map<String, Object?> toJson() => <String, Object?>{
        'link': link,
        'service': service.name,
        'kind': kind,
        'title': title,
        'artist': artist,
        'coverUrl': coverUrl,
        'tracks': tracks.map((Track t) => t.toJson()).toList(),
      };

  static Album fromJson(Map<String, Object?> json) {
    final List<Object?> raw = (json['tracks'] as List<Object?>?) ?? <Object?>[];
    return Album(
      link: (json['link'] as String?) ?? '',
      service: MusicService.values.firstWhere(
        (MusicService s) => s.name == json['service'],
        orElse: () => MusicService.spotify,
      ),
      kind: (json['kind'] as String?) ?? 'album',
      title: (json['title'] as String?) ?? '',
      artist: (json['artist'] as String?) ?? '',
      coverUrl: (json['coverUrl'] as String?) ?? '',
      tracks: raw.whereType<Map<String, Object?>>().map(Track.fromJson).toList(),
    );
  }
}

/// "3:41"
String formatDuration(int seconds) {
  final int m = seconds ~/ 60;
  final int s = seconds % 60;
  return '$m:${s.toString().padLeft(2, '0')}';
}
