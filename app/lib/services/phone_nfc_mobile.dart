import 'dart:async';
import 'dart:convert';

import 'package:flutter/foundation.dart';
import 'package:nfc_manager/ndef_record.dart';
import 'package:nfc_manager/nfc_manager.dart';
import 'package:nfc_manager/nfc_manager_android.dart';
import 'package:nfc_manager/nfc_manager_ios.dart';

import 'zaparoo.dart';

class NfcWriteException implements Exception {
  const NfcWriteException(this.message);

  final String message;

  @override
  String toString() => message;
}

bool get _isPhone => defaultTargetPlatform == TargetPlatform.android || defaultTargetPlatform == TargetPlatform.iOS;

Future<bool> phoneNfcAvailable() async {
  if (!_isPhone) {
    return false;
  }
  try {
    return await NfcManager.instance.checkAvailability() == NfcAvailability.enabled;
  } catch (_) {
    return false;
  }
}

/// One NDEF record holding the link, the same record the device writes.
NdefRecord uriRecord(String link) {
  const List<(int, String)> prefixes = <(int, String)>[
    (0x02, 'https://www.'),
    (0x01, 'http://www.'),
    (0x04, 'https://'),
    (0x03, 'http://'),
  ];
  int code = 0;
  String rest = link;
  for (final (int c, String p) in prefixes) {
    if (link.startsWith(p)) {
      code = c;
      rest = link.substring(p.length);
      break;
    }
  }
  return NdefRecord(
    typeNameFormat: TypeNameFormat.wellKnown,
    type: Uint8List.fromList(<int>[0x55]),
    identifier: Uint8List(0),
    payload: Uint8List.fromList(<int>[code, ...utf8.encode(rest)]),
  );
}

/// One NDEF text record, for a game: the kind Zaparoo's own readers take.
NdefRecord textRecord(String text) {
  return NdefRecord(
    typeNameFormat: TypeNameFormat.wellKnown,
    type: Uint8List.fromList(<int>[0x54]),
    identifier: Uint8List(0),
    payload: Uint8List.fromList(<int>[0x02, ...ascii.encode('en'), ...utf8.encode(text)]),
  );
}

/// Waits for a card at the phone and writes the link, or the text of a game, to it. Completes when it is written.
Future<void> writeLinkWithPhone(String link) {
  final Completer<void> done = Completer<void>();
  final NdefRecord record = isGameText(link) ? textRecord(link) : uriRecord(link);
  final NdefMessage message = NdefMessage(records: <NdefRecord>[record]);
  final int size = record.payload.length + 8;

  void fail(Object error) {
    if (!done.isCompleted) {
      done.completeError(error);
    }
  }

  NfcManager.instance.startSession(
    pollingOptions: <NfcPollingOption>{NfcPollingOption.iso14443},
    alertMessageIos: 'Hold the card to the top of the phone.',
    onSessionErrorIos: (error) => fail(const NfcWriteException('Stopped before a card was written.')),
    onDiscovered: (NfcTag tag) async {
      try {
        if (defaultTargetPlatform == TargetPlatform.iOS) {
          final NdefIos? ndef = NdefIos.from(tag);
          if (ndef == null) {
            throw const NfcWriteException('This card cannot hold a link. Use NTAG213, 215 or 216.');
          }
          final QueryNdefStatusResponseIos status = await ndef.queryNdefStatus();
          if (status.status != NdefStatusIos.readWrite) {
            throw const NfcWriteException('This card is locked.');
          }
          if (status.capacity < size) {
            throw NfcWriteException('Card too small: needs $size bytes, holds ${status.capacity}.');
          }
          await ndef.writeNdef(message);
        } else {
          final NdefAndroid? ndef = NdefAndroid.from(tag);
          if (ndef == null) {
            throw const NfcWriteException('This card cannot hold a link. Use NTAG213, 215 or 216.');
          }
          if (!ndef.isWritable) {
            throw const NfcWriteException('This card is locked.');
          }
          if (ndef.maxSize < size) {
            throw NfcWriteException('Card too small: needs $size bytes, holds ${ndef.maxSize}.');
          }
          await ndef.writeNdefMessage(message);
        }
        await NfcManager.instance.stopSession(alertMessageIos: 'Card written.');
        if (!done.isCompleted) {
          done.complete();
        }
      } catch (error) {
        await NfcManager.instance.stopSession(errorMessageIos: 'The card was not written.');
        fail(error is NfcWriteException ? error : const NfcWriteException('The card moved. Hold it still and try again.'));
      }
    },
  );
  return done.future;
}

Future<void> cancelPhoneWrite() async {
  try {
    await NfcManager.instance.stopSession();
  } catch (_) {
    // No session was open.
  }
}
