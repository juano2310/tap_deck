import 'dart:convert';
import 'dart:typed_data';

import 'deck_client.dart';

/// A firmware file, and what it says about itself.
class FirmwareImage {
  const FirmwareImage._(this.bytes, this.board, this.version);

  /// Reads [bytes], and throws a [DeckException] when the Tap Deck cannot take them.
  factory FirmwareImage.parse(Uint8List bytes) {
    final String text = latin1.decode(bytes);
    // Every firmware carries this text (updater.cpp): the device looks for it too.
    final String? board = RegExp(r'TAPDECK-BOARD=([^;]{1,30});').firstMatch(text)?.group(1);
    if (board == null) {
      throw const DeckException('That is not a Tap Deck firmware file.');
    }
    // The program by itself starts with these two marks. The file for USB has other things before it.
    final bool program =
        bytes.length > 36 && bytes[0] == 0xE9 && ByteData.sublistView(bytes).getUint32(32, Endian.little) == 0xABCD5432;
    if (!program) {
      throw const DeckException('That file is for USB. Choose the one that ends in -app.bin.');
    }
    // What the device says on its serial port when it starts.
    final String version = RegExp(r'Tap Deck (\d+\.\d+\.\d+[-\w]*)\n').firstMatch(text)?.group(1) ?? '';
    return FirmwareImage._(bytes, board, version);
  }

  final Uint8List bytes;

  /// Which board it is for.
  final String board;

  /// Empty when it does not say.
  final String version;
}
