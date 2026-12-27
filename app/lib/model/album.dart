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
  /// A white card takes the dark version of the logo, which has a file of its own.
  String logoAsset(CardGround ground) {
    final String name = switch (this) {
      MusicService.spotify => 'spotify',
      MusicService.appleMusic => 'apple_music',
      MusicService.tidal => 'tidal',
      MusicService.deezer => 'deezer',
    };
    return 'assets/brands/$name${ground.isLight ? '_dark' : ''}.png';
  }
}

/// What the card is printed on, and so which inks its text takes.
enum CardGround {
  /// Black ground, light text.
  black,

  /// White ground, dark text.
  white,

  /// No ground, light text: for cards that are black themselves.
  clear;

  /// Dark text on this ground.
  bool get isLight => this == CardGround.white;
}

class Track {
  const Track({required this.title, this.seconds = 0, this.artist = '', this.rank = 0});

  final String title;

  /// 0 when the length is not known.
  final int seconds;

  /// Empty when it is not known.
  final String artist;

  /// How much the song is played on Deezer, the more the higher. 0 when it is not known.
  final int rank;

  Map<String, Object?> toJson() => <String, Object?>{
        'title': title,
        'seconds': seconds,
        if (artist.isNotEmpty) 'artist': artist,
        if (rank > 0) 'rank': rank,
      };

  static Track fromJson(Map<String, Object?> json) {
    return Track(
      title: (json['title'] as String?) ?? '',
      seconds: (json['seconds'] as num?)?.toInt() ?? 0,
      artist: (json['artist'] as String?) ?? '',
      rank: (json['rank'] as num?)?.toInt() ?? 0,
    );
  }
}

/// What one card holds: the link the speakers play, or the text that starts a game, and what gets
/// printed. For a game the artist is the system it runs on.
class Album {
  const Album({
    required this.link,
    required this.service,
    required this.kind,
    required this.title,
    required this.artist,
    required this.tracks,
    this.coverUrl = '',
    this.ground = CardGround.white,
    this.about = '',
    this.snapUrl = '',
    this.facts = const <String, String>{},
  });

  static const String gameKind = 'game';

  bool get isGame => kind == gameKind;

  /// Where it plays, as printed on the front.
  String get source => isGame ? 'MiSTer' : service.label;

  /// What is written to the card: a share link, or for a game Zaparoo's text.
  final String link;
  final MusicService service;

  /// album, playlist, track...
  final String kind;
  final String title;
  final String artist;
  final List<Track> tracks;
  final String coverUrl;
  final CardGround ground;

  /// The description typed for the back of the card. Empty: one is made when the songs do
  /// not fit (card/card_about.dart). For a game it is a note under the facts.
  final String about;

  /// A game's screenshot, for the back.
  final String snapUrl;

  /// What is known about a game, in the order it is printed: Year, Developer, Genre...
  final Map<String, String> facts;

  int get totalSeconds => tracks.fold<int>(0, (int sum, Track t) => sum + t.seconds);

  Album copyWith({
    String? link,
    MusicService? service,
    String? kind,
    String? title,
    String? artist,
    List<Track>? tracks,
    String? coverUrl,
    CardGround? ground,
    String? about,
    String? snapUrl,
    Map<String, String>? facts,
  }) {
    return Album(
      link: link ?? this.link,
      service: service ?? this.service,
      kind: kind ?? this.kind,
      title: title ?? this.title,
      artist: artist ?? this.artist,
      tracks: tracks ?? this.tracks,
      coverUrl: coverUrl ?? this.coverUrl,
      ground: ground ?? this.ground,
      about: about ?? this.about,
      snapUrl: snapUrl ?? this.snapUrl,
      facts: facts ?? this.facts,
    );
  }

  Map<String, Object?> toJson() => <String, Object?>{
        'link': link,
        'service': service.name,
        'kind': kind,
        'title': title,
        'artist': artist,
        'coverUrl': coverUrl,
        'ground': ground.name,
        'about': about,
        if (snapUrl.isNotEmpty) 'snapUrl': snapUrl,
        if (facts.isNotEmpty) 'facts': facts,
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
      ground: CardGround.values.firstWhere(
        (CardGround g) => g.name == json['ground'],
        orElse: () => CardGround.black, // cards saved before there was a choice
      ),
      about: (json['about'] as String?) ?? '',
      snapUrl: (json['snapUrl'] as String?) ?? '',
      facts: <String, String>{
        if (json['facts'] case final Map<String, Object?> facts)
          for (final MapEntry<String, Object?> f in facts.entries) f.key: '${f.value}',
      },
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
