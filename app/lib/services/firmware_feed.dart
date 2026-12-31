import 'dart:convert';
import 'dart:typed_data';

import 'package:crypto/crypto.dart';
import 'package:http/http.dart' as http;

import 'deck_client.dart';

/// Sends a firmware image to the device; [onProgress] gets 0 to 1.
typedef InstallFirmware = Future<void> Function(Uint8List image, void Function(double done) onProgress);

class FirmwareFile {
  const FirmwareFile({required this.file, required this.size, required this.sha256});

  final String file;
  final int size;
  final String sha256;
}

/// The newest firmware, with one file for each board.
class FirmwareRelease {
  const FirmwareRelease({required this.version, required this.files});

  final String version;
  final Map<String, FirmwareFile> files;
}

/// Reads the firmware the project's web site publishes (made by .github/workflows/pages.yml).
class FirmwareFeed {
  FirmwareFeed({http.Client? client}) : _client = client ?? http.Client();

  static const String address = 'https://juano2310.github.io/tap_deck/firmware/';

  final http.Client _client;

  Future<http.Response> _get(String file, Duration limit) async {
    final http.Response response;
    try {
      response = await _client.get(Uri.parse('$address$file')).timeout(limit);
    } catch (_) {
      throw const DeckException('The firmware site did not answer. Check the internet connection.');
    }
    if (response.statusCode == 404) {
      throw const DeckException('No firmware has been published yet.');
    }
    if (response.statusCode != 200) {
      throw DeckException('The firmware site answered ${response.statusCode}.');
    }
    return response;
  }

  Future<FirmwareRelease> latest() async {
    final http.Response response = await _get('manifest.json', const Duration(seconds: 12));
    try {
      final Map<String, Object?> json = jsonDecode(utf8.decode(response.bodyBytes)) as Map<String, Object?>;
      final Map<String, Object?> boards = json['boards']! as Map<String, Object?>;
      final Map<String, FirmwareFile> files = <String, FirmwareFile>{};
      for (final MapEntry<String, Object?> board in boards.entries) {
        final Map<String, Object?> app = (board.value! as Map<String, Object?>)['app']! as Map<String, Object?>;
        files[board.key] = FirmwareFile(
          file: app['file']! as String,
          size: app['size']! as int,
          sha256: app['sha256']! as String,
        );
      }
      return FirmwareRelease(version: json['version']! as String, files: files);
    } catch (_) {
      throw const DeckException('The firmware list could not be read.');
    }
  }

  /// The image for [board], checked against the checksum in the list.
  Future<Uint8List> download(FirmwareRelease release, String board) async {
    final FirmwareFile? file = release.files[board];
    if (file == null) {
      throw const DeckException('There is no firmware for this board.');
    }
    final Uint8List image = (await _get(file.file, const Duration(seconds: 90))).bodyBytes;
    if (image.length != file.size || sha256.convert(image).toString() != file.sha256) {
      throw const DeckException('The download was damaged. Try again.');
    }
    return image;
  }

  /// Whether [version] is one of a release. A build from source has a suffix, like 0.0.0-dev.
  static bool isRelease(String version) => RegExp(r'^\d+\.\d+\.\d+$').hasMatch(version.trim());

  /// Whether [offered] should be offered to a device that runs [installed]. A build that is
  /// not a release (it has a suffix) is always offered the release.
  static bool isNewer(String offered, String installed) {
    List<int>? parts(String version) {
      final RegExpMatch? m = RegExp(r'^(\d+)\.(\d+)\.(\d+)$').firstMatch(version.trim());
      return m == null ? null : <int>[for (int i = 1; i <= 3; i++) int.parse(m.group(i)!)];
    }

    final List<int>? a = parts(offered);
    final List<int>? b = parts(installed);
    if (a == null) {
      return false;
    }
    if (b == null) {
      return true;
    }
    for (int i = 0; i < 3; i++) {
      if (a[i] != b[i]) {
        return a[i] > b[i];
      }
    }
    return false;
  }
}
