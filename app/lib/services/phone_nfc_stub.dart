/// Browsers have no NFC the app can use; cards are written by the device there.
Future<bool> phoneNfcAvailable() async => false;

Future<void> writeLinkWithPhone(String link) {
  throw UnsupportedError('This device cannot write cards itself.');
}

Future<void> cancelPhoneWrite() async {}
