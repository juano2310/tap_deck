// Finishes the Android, iOS and web projects that `flutter create .` generates: NFC, Bluetooth, plain
// HTTP to the device on the local network, the app's name and its icon.
//
//   flutter create --platforms=android,ios,web --org dev.tapdeck --project-name tap_deck .
//   dart run tool/setup_platforms.dart
//
// Safe to run more than once: entries that are already there are left alone.
import 'dart:io';

const String _androidPermissions = '''
    <!-- Tap Deck: write cards with the phone, talk to the device and the album lookups -->
    <uses-permission android:name="android.permission.NFC" />
    <uses-permission android:name="android.permission.INTERNET" />
    <uses-feature android:name="android.hardware.nfc" android:required="false" />
''';

const String _androidBluetooth = '''
    <!-- Tap Deck: set the Wi-Fi and update the firmware over Bluetooth -->
    <uses-permission android:name="android.permission.BLUETOOTH_SCAN" android:usesPermissionFlags="neverForLocation" />
    <uses-permission android:name="android.permission.BLUETOOTH_CONNECT" />
    <uses-permission android:name="android.permission.BLUETOOTH" android:maxSdkVersion="30" />
    <uses-permission android:name="android.permission.BLUETOOTH_ADMIN" android:maxSdkVersion="30" />
    <uses-permission android:name="android.permission.ACCESS_FINE_LOCATION" android:maxSdkVersion="30" />
    <uses-feature android:name="android.hardware.bluetooth_le" android:required="false" />
''';

// The device speaks plain HTTP on the home network.
const String _androidCleartext = ' android:usesCleartextTraffic="true"';

const String _iosKeys = '''
\t<key>NFCReaderUsageDescription</key>
\t<string>Tap Deck writes the album link to your cards.</string>
\t<key>NSLocalNetworkUsageDescription</key>
\t<string>Tap Deck talks to the device on your network.</string>
\t<key>NSAppTransportSecurity</key>
\t<dict>
\t\t<key>NSAllowsLocalNetworking</key>
\t\t<true/>
\t</dict>
''';

const String _iosBluetooth = '''
\t<key>NSBluetoothAlwaysUsageDescription</key>
\t<string>Tap Deck sets up and updates the device over Bluetooth.</string>
\t<key>NSBluetoothPeripheralUsageDescription</key>
\t<string>Tap Deck sets up and updates the device over Bluetooth.</string>
''';

const String _iosEntitlements = '''<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0">
<dict>
\t<key>com.apple.developer.nfc.readersession.formats</key>
\t<array>
\t\t<string>TAG</string>
\t</array>
</dict>
</plist>
''';

void patchFile(String path, {required String marker, required String anchor, required String insert, bool after = false}) {
  final File file = File(path);
  if (!file.existsSync()) {
    stdout.writeln('skip     $path (not found; run "flutter create ." first)');
    return;
  }
  final String text = file.readAsStringSync();
  if (text.contains(marker)) {
    stdout.writeln('ok       $path (already set)');
    return;
  }
  final int at = text.indexOf(anchor);
  if (at < 0) {
    stdout.writeln('skip     $path (could not find "$anchor")');
    return;
  }
  final int where = after ? at + anchor.length : at;
  file.writeAsStringSync(text.substring(0, where) + insert + text.substring(where));
  stdout.writeln('patched  $path');
}

/// Copies the files in [from] over the ones in [to]: the launcher icons (made by
/// assets/logo/logo.py) and the web page the app loads in.
void copyIcons(String from, String to) {
  final Directory source = Directory(from);
  if (!source.existsSync() || !Directory(to).existsSync()) {
    return;
  }
  int count = 0;
  for (final FileSystemEntity entity in source.listSync(recursive: true)) {
    if (entity is File) {
      final String name = entity.path.substring(source.path.length + 1).replaceAll('\\', '/');
      final File target = File('$to/$name');
      target.parent.createSync(recursive: true);
      entity.copySync(target.path);
      count++;
    }
  }
  stdout.writeln('icons    $to ($count files)');
}

void replaceInFile(String path, Pattern from, String to) {
  final File file = File(path);
  if (!file.existsSync()) {
    return;
  }
  final String text = file.readAsStringSync();
  final String changed = text.replaceFirst(from, to);
  if (changed != text) {
    file.writeAsStringSync(changed);
    stdout.writeln('updated  $path');
  }
}

void main() {
  const String manifest = 'android/app/src/main/AndroidManifest.xml';
  patchFile(manifest, marker: 'android.permission.NFC', anchor: '    <application', insert: _androidPermissions);
  patchFile(manifest, marker: 'BLUETOOTH_CONNECT', anchor: '    <application', insert: _androidBluetooth);
  patchFile(manifest, marker: 'usesCleartextTraffic', anchor: '<application', insert: _androidCleartext, after: true);
  replaceInFile(manifest, RegExp(r'android:label="[^"]*"'), 'android:label="Tap Deck"');

  const String plist = 'ios/Runner/Info.plist';
  patchFile(plist, marker: 'NFCReaderUsageDescription', anchor: '<key>CFBundleDevelopmentRegion</key>', insert: _iosKeys.trimLeft());
  patchFile(plist, marker: 'NSBluetoothAlwaysUsageDescription', anchor: '<key>CFBundleDevelopmentRegion</key>', insert: _iosBluetooth.trimLeft());
  replaceInFile(
    plist,
    RegExp(r'<key>CFBundleDisplayName</key>\s*<string>[^<]*</string>'),
    '<key>CFBundleDisplayName</key>\n\t<string>Tap Deck</string>',
  );

  copyIcons('tool/icons/android', 'android/app/src/main/res');
  copyIcons('tool/icons/ios', 'ios/Runner/Assets.xcassets/AppIcon.appiconset');
  copyIcons('tool/icons/web', 'web');
  copyIcons('tool/web', 'web'); // index.html with the loading screen
  const String webManifest = 'web/manifest.json';
  replaceInFile(webManifest, RegExp(r'"name": "[^"]*"'), '"name": "Tap Deck"');
  replaceInFile(webManifest, RegExp(r'"short_name": "[^"]*"'), '"short_name": "Tap Deck"');
  replaceInFile(webManifest, RegExp(r'"background_color": "[^"]*"'), '"background_color": "#0A0A09"');
  replaceInFile(webManifest, RegExp(r'"theme_color": "[^"]*"'), '"theme_color": "#0A0A09"');
  replaceInFile(webManifest, RegExp(r'"description": "[^"]*"'), '"description": "Makes and programs album cards for the Tap Deck."');
  // The page has a wide layout, so an installed copy may turn with the tablet.
  replaceInFile(webManifest, RegExp(r'"orientation": "[^"]*"'), '"orientation": "any"');
  replaceInFile('web/index.html', RegExp(r'<title>[^<]*</title>'), '<title>Tap Deck</title>');
  replaceInFile('web/index.html', RegExp(r'name="apple-mobile-web-app-title" content="[^"]*"'), 'name="apple-mobile-web-app-title" content="Tap Deck"');

  final File entitlements = File('ios/Runner/Runner.entitlements');
  if (Directory('ios/Runner').existsSync() && !entitlements.existsSync()) {
    entitlements.writeAsStringSync(_iosEntitlements);
    stdout.writeln('created  ${entitlements.path}');
  }

  stdout.writeln('');
  stdout.writeln('iOS, once, in Xcode (ios/Runner.xcworkspace): Runner > Signing & Capabilities >');
  stdout.writeln('+ Capability > Near Field Communication Tag Reading, and pick your team.');
}
