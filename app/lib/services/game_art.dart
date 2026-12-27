import 'dart:convert';

import 'package:http/http.dart' as http;

import 'zaparoo.dart';

/// Box art and screenshots for games, from the libretro thumbnails that RetroArch uses too. They lie on GitHub, one
/// repository for each system, one PNG for each release of a game, named after it.
class GameArt {
  GameArt({http.Client? client}) : _client = client ?? http.Client();

  /// The one the app uses; tests put their own here.
  static GameArt shared = GameArt();

  final http.Client _client;

  /// The names in a folder of a repository, asked for once.
  final Map<String, Future<List<ArtFile>>> _lists = <String, Future<List<ArtFile>>>{};

  static const String _owner = 'libretro-thumbnails';

  /// The address of the picture for the game that [script] starts ("@SNES/Title (region:us)"), empty
  /// when there is none or the library cannot be reached.
  Future<String> find(String script) => _picture(script, 'Named_Boxarts');

  /// The address of a screenshot. [cover] is the box art's address, if it is known: mostly the
  /// screenshot has the same name, which saves asking for the long list.
  Future<String> findSnap(String script, {String cover = ''}) async {
    final String same = cover.replaceFirst('/Named_Boxarts/', '/Named_Snaps/');
    if (same != cover) {
      try {
        final http.Response response = await _client.get(Uri.parse(same)).timeout(const Duration(seconds: 15));
        final List<int> b = response.bodyBytes;
        if (response.statusCode == 200 && b.length > 100 && b[0] == 0x89 && b[1] == 0x50) {
          return same;
        }
      } catch (_) {
        // Then by the list.
      }
    }
    return _picture(script, 'Named_Snaps');
  }

  Future<String> _picture(String script, String folder) async {
    if (!script.startsWith('@') || !script.contains('/')) {
      return '';
    }
    final String title = _titleOf(script);
    for (final String repository in _repositoriesOf(script)) {
      try {
        final ArtFile? file = bestArt(title, await _list('$repository/$folder'));
        if (file != null) {
          return await _address('$repository/master/$folder', file);
        }
      } catch (_) {
        // Try the next one.
      }
    }
    return '';
  }

  static String _titleOf(String script) => gameTitle(script.substring(script.indexOf('/') + 1));

  static List<String> _repositoriesOf(String script) {
    final String system = script.substring(1, script.indexOf('/')).toLowerCase().replaceAll(RegExp(r'[^a-z0-9]'), '');
    return _repositories[system] ?? const <String>[];
  }

  /// What RetroArch's database knows about the game, in the order of [factFiles]. Empty when it
  /// knows nothing or cannot be reached.
  Future<Map<String, String>> facts(String script) async {
    if (!script.startsWith('@') || !script.contains('/')) {
      return <String, String>{};
    }
    final String title = _titleOf(script);
    final List<String> repositories = _repositoriesOf(script);
    final Map<String, String> found = <String, String>{};
    if (repositories.any((String r) => r == 'MAME' || r.startsWith('FBNeo'))) {
      final String body = await _dat('fbneo-split/FBNeo - Arcade Games.dat');
      for (final MapEntry<String, (String, String)> f in factFiles.entries) {
        final String value = factFrom(body, title, f.value.$2);
        if (value.isNotEmpty) {
          found[f.key] = value;
        }
      }
    }
    if (found.isEmpty && repositories.isNotEmpty) {
      final String system = repositories.first.replaceAll('_', ' ');
      final List<String> bodies = await Future.wait(<Future<String>>[
        for (final (String folder, String _) in factFiles.values) _dat('$folder/$system.dat'),
      ]);
      int i = 0;
      for (final MapEntry<String, (String, String)> f in factFiles.entries) {
        final String value = factFrom(bodies[i++], title, f.value.$2);
        if (value.isNotEmpty) {
          found[f.key] = value;
        }
      }
    }
    if (found['Publisher'] == found['Developer']) {
      found.remove('Publisher'); // said once is enough
    }
    return found;
  }

  final Map<String, String> _dats = <String, String>{};

  Future<String> _dat(String path) async {
    final String? known = _dats[path];
    if (known != null) {
      return known;
    }
    try {
      final http.Response response = await _client
          .get(Uri.https('raw.githubusercontent.com', '/libretro/libretro-database/master/metadat/$path'))
          .timeout(const Duration(seconds: 25));
      if (response.statusCode == 200) {
        return _dats[path] = utf8.decode(response.bodyBytes, allowMalformed: true);
      }
    } catch (_) {
      // Then without.
    }
    return '';
  }

  Future<List<ArtFile>> _list(String place) async {
    final Future<List<ArtFile>> list = _lists[place] ??= _load(place);
    try {
      return await list;
    } catch (_) {
      _lists.remove(place); // ask again next time
      rethrow;
    }
  }

  Future<List<ArtFile>> _load(String place) async {
    final List<String> at = place.split('/');
    final http.Response response = await _client
        .get(Uri.parse('https://api.github.com/repos/$_owner/${at.first}/git/trees/master:${at.last}'))
        .timeout(const Duration(seconds: 25));
    if (response.statusCode != 200) {
      throw StateError('The picture library answered ${response.statusCode}.');
    }
    return parseArtList(utf8.decode(response.bodyBytes));
  }

  Future<String> _address(String folder, ArtFile file) async {
    String at(String name) => Uri.https(
          'raw.githubusercontent.com',
          '/$_owner/$folder/$name.png',
        ).toString();
    if (!file.link) {
      return at(file.name);
    }
    // A link to another picture: the file holds that one's name.
    final http.Response response = await _client.get(Uri.parse(at(file.name))).timeout(const Duration(seconds: 15));
    final String target = utf8.decode(response.bodyBytes, allowMalformed: true).trim().split('/').last;
    if (response.statusCode != 200 || !target.endsWith('.png')) {
      return '';
    }
    return at(target.substring(0, target.length - 4));
  }
}

/// The facts on a card: the folder of the database each is in, and its word there.
const Map<String, (String, String)> factFiles = <String, (String, String)>{
  'Year': ('releaseyear', 'releaseyear'),
  'Developer': ('developer', 'developer'),
  'Publisher': ('publisher', 'publisher'),
  'Genre': ('genre', 'genre'),
  'Players': ('maxusers', 'users'),
};

final RegExp _gameName = RegExp(r'^\s*(?:comment|name) "(.*)"\s*$');

/// Reads [word] for the game called [title] out of a database file. Its entries look like
/// game ( comment "Title (USA)" developer "Somebody" rom ( ... ) ), a line for each part.
String factFrom(String body, String title, String word) {
  final RegExp line = RegExp('^\\s*$word "?([^"]*)"?\\s*\$');
  final List<ArtFile> names = <ArtFile>[];
  final Map<String, String> values = <String, String>{};
  String name = '';
  for (final String l in const LineSplitter().convert(body)) {
    final RegExpMatch? n = _gameName.firstMatch(l);
    if (n != null) {
      name = n.group(1)!;
      continue;
    }
    final String? value = name.isEmpty ? null : line.firstMatch(l)?.group(1)?.trim();
    if (value != null && value.isNotEmpty && !values.containsKey(name)) {
      values[name] = value;
      names.add(ArtFile(name));
    }
  }
  // "Taito America (Romstar license)": the row is short.
  return (values[bestArt(title, names)?.name] ?? '').replaceFirst(RegExp(r'\s*\([^)]*\)$'), '');
}

class ArtFile {
  const ArtFile(this.name, {this.link = false});

  /// Without the ".png".
  final String name;
  final bool link;
}

List<ArtFile> parseArtList(String body) {
  final Object? json = jsonDecode(body);
  final Object? tree = json is Map<String, Object?> ? json['tree'] : null;
  return <ArtFile>[
    if (tree is List<Object?>)
      for (final Object? item in tree)
        if (item is Map<String, Object?>)
          if (item['path'] case final String path when path.endsWith('.png'))
            ArtFile(path.substring(0, path.length - 4), link: item['mode'] == '120000'),
  ];
}

/// A name reduced to what has to agree: no brackets, no article, no punctuation.
String artKey(String name) => gameTitle(name)
    .toLowerCase()
    .replaceAll('&', 'and')
    .replaceAll('_', ' ')
    .replaceFirst(RegExp(r'^(the|a|an) '), '')
    .replaceFirst(RegExp(r', (the|a|an)\b'), '')
    .replaceAll(RegExp(r'[^a-z0-9]'), '');

final RegExp _subtitle = RegExp(r'\s+-\s+|\s*[:_/]\s+');

/// The picture that fits [title] best, null when none does. The American release comes before the
/// others, and a finished game before a prototype.
ArtFile? bestArt(String title, List<ArtFile> files) {
  final String key = artKey(title);
  if (key.isEmpty) {
    return null;
  }
  List<ArtFile> fits = files.where((ArtFile f) => artKey(f.name) == key).toList();
  if (fits.isEmpty) {
    // One of the two may have a subtitle that the other lacks.
    final String short = artKey(title.split(_subtitle).first);
    fits = files
        .where((ArtFile f) => artKey(f.name.split(_subtitle).first) == key || (short.isNotEmpty && artKey(f.name) == short))
        .toList();
  }
  if (fits.isEmpty) {
    return null;
  }
  int order(ArtFile f) {
    final String n = f.name.toLowerCase();
    final int region = n.contains('usa') || n.contains('(us')
        ? 0
        : n.contains('world')
            ? 1
            : n.contains('europe')
                ? 2
                : n.contains('japan')
                    ? 4
                    : 3;
    final bool odd = n.contains(RegExp('beta|proto|demo|pirate|hack|bootleg'));
    return (odd ? 100000 : 0) + region * 10000 + (f.link ? 5000 : 0) + n.length;
  }

  fits.sort((ArtFile a, ArtFile b) => order(a).compareTo(order(b)));
  return fits.first;
}

/// Zaparoo's names of the systems, in small letters, and where their pictures are.
const Map<String, List<String>> _repositories = <String, List<String>>{
  'arcade': <String>['MAME', 'FBNeo_-_Arcade_Games'],
  'nes': <String>['Nintendo_-_Nintendo_Entertainment_System'],
  'fds': <String>['Nintendo_-_Family_Computer_Disk_System'],
  'snes': <String>['Nintendo_-_Super_Nintendo_Entertainment_System'],
  'gameboy': <String>['Nintendo_-_Game_Boy'],
  'gameboycolor': <String>['Nintendo_-_Game_Boy_Color'],
  'gba': <String>['Nintendo_-_Game_Boy_Advance'],
  'nintendo64': <String>['Nintendo_-_Nintendo_64'],
  'virtualboy': <String>['Nintendo_-_Virtual_Boy'],
  'pokemonmini': <String>['Nintendo_-_Pokemon_Mini'],
  'genesis': <String>['Sega_-_Mega_Drive_-_Genesis'],
  'mastersystem': <String>['Sega_-_Master_System_-_Mark_III'],
  'gamegear': <String>['Sega_-_Game_Gear'],
  'sg1000': <String>['Sega_-_SG-1000'],
  'megacd': <String>['Sega_-_Mega-CD_-_Sega_CD'],
  'sega32x': <String>['Sega_-_32X'],
  'saturn': <String>['Sega_-_Saturn'],
  'psx': <String>['Sony_-_PlayStation'],
  'turbografx16': <String>['NEC_-_PC_Engine_-_TurboGrafx_16'],
  'turbografx16cd': <String>['NEC_-_PC_Engine_CD_-_TurboGrafx-CD'],
  'supergrafx': <String>['NEC_-_PC_Engine_SuperGrafx'],
  'neogeo': <String>['SNK_-_Neo_Geo', 'FBNeo_-_Arcade_Games', 'MAME'],
  'neogeocd': <String>['SNK_-_Neo_Geo_CD'],
  'neogeopocket': <String>['SNK_-_Neo_Geo_Pocket'],
  'neogeopocketcolor': <String>['SNK_-_Neo_Geo_Pocket_Color'],
  'atari2600': <String>['Atari_-_2600'],
  'atari5200': <String>['Atari_-_5200'],
  'atari7800': <String>['Atari_-_7800'],
  'atarilynx': <String>['Atari_-_Lynx'],
  'jaguar': <String>['Atari_-_Jaguar'],
  'atarist': <String>['Atari_-_ST'],
  'amiga': <String>['Commodore_-_Amiga'],
  'c64': <String>['Commodore_-_64'],
  'vic20': <String>['Commodore_-_VIC-20'],
  'dos': <String>['DOS'],
  'msx': <String>['Microsoft_-_MSX'],
  'msx2': <String>['Microsoft_-_MSX2'],
  'colecovision': <String>['Coleco_-_ColecoVision'],
  'intellivision': <String>['Mattel_-_Intellivision'],
  'vectrex': <String>['GCE_-_Vectrex'],
  'wonderswan': <String>['Bandai_-_WonderSwan'],
  'wonderswancolor': <String>['Bandai_-_WonderSwan_Color'],
  'odyssey2': <String>['Magnavox_-_Odyssey2'],
  'channelf': <String>['Fairchild_-_Channel_F'],
  'zxspectrum': <String>['Sinclair_-_ZX_Spectrum'],
  'x68000': <String>['Sharp_-_X68000'],
  'amstrad': <String>['Amstrad_-_CPC'],
  'supervision': <String>['Watara_-_Supervision'],
  'arcadia': <String>['Emerson_-_Arcadia_2001'],
};
