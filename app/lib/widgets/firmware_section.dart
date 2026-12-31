import 'dart:typed_data';

import 'package:file_picker/file_picker.dart';
import 'package:flutter/material.dart';

import '../services/deck_client.dart';
import '../services/firmware_feed.dart';
import '../services/firmware_image.dart';
import '../theme/fox_theme.dart';
import 'fox_widgets.dart';

/// Lets a firmware file be chosen; null when none was.
Future<Uint8List?> pickFirmware() async {
  final PlatformFile? file = await FilePicker.pickFile(dialogTitle: 'Choose a firmware file');
  return file?.readAsBytes();
}

/// Shows the installed and the latest firmware, and installs the latest, or a file.
class FirmwareSection extends StatefulWidget {
  const FirmwareSection({
    super.key,
    required this.board,
    required this.version,
    required this.install,
    required this.onBusy,
    required this.onInstalled,
    this.feed,
    this.pick = pickFirmware,
    this.startNow = false,
  });

  /// Which board the device has, empty when its firmware is too old to say.
  final String board;
  final String version;
  final InstallFirmware install;

  /// True from the start of the download until the device has answered.
  final ValueChanged<bool> onBusy;
  final VoidCallback onInstalled;
  final FirmwareFeed? feed;
  final Future<Uint8List?> Function() pick;

  /// Installs the latest version as soon as it is known, if it is newer: it was asked for on another screen.
  final bool startNow;

  @override
  State<FirmwareSection> createState() => _FirmwareSectionState();
}

class _FirmwareSectionState extends State<FirmwareSection> with AutomaticKeepAliveClientMixin<FirmwareSection> {
  late final FirmwareFeed _feed = widget.feed ?? FirmwareFeed();
  FirmwareRelease? _latest;
  String? _error;
  String? _step;
  double? _done;
  bool _installed = false;
  late bool _startNow = widget.startNow;

  bool get _busy => _step != null;

  // The section stays alive when it scrolls out of view in the middle of an update.
  @override
  bool get wantKeepAlive => true;

  @override
  void initState() {
    super.initState();
    if (widget.board.isNotEmpty) {
      _check();
    }
  }

  void _show(VoidCallback change) {
    if (mounted) {
      setState(change);
    }
  }

  Future<void> _check() async {
    final bool start = _startNow;
    _startNow = false;
    if (_error != null) {
      _show(() => _error = null);
    }
    try {
      final FirmwareRelease release = await _feed.latest();
      _show(() => _latest = release);
      if (start && mounted && FirmwareFeed.isNewer(release.version, widget.version)) {
        await _install(release);
      }
    } on DeckException catch (e) {
      _show(() => _error = e.message);
    }
  }

  Future<void> _install(FirmwareRelease release) =>
      _send('Downloading.', () => _feed.download(release, widget.board));

  Future<void> _fromFile() async {
    _show(() => _error = null);
    // Stops the questions to the device: one without an answer would take this section off the screen.
    widget.onBusy(true);
    FirmwareImage? image;
    try {
      image = await _choose();
    } finally {
      if (image == null) {
        widget.onBusy(false);
      }
    }
    final Uint8List? bytes = image?.bytes;
    if (bytes != null) {
      await _send('Installing.', () async => bytes);
    }
  }

  /// A file that fits this device, and that the user is sure about.
  Future<FirmwareImage?> _choose() async {
    final FirmwareImage image;
    try {
      final Uint8List? bytes = await widget.pick();
      if (bytes == null) {
        return null;
      }
      image = FirmwareImage.parse(bytes);
    } on DeckException catch (e) {
      _show(() => _error = e.message);
      return null;
    } catch (_) {
      _show(() => _error = 'That file could not be read.');
      return null;
    }
    if (!mounted) {
      return null;
    }
    if (image.board != widget.board) {
      _show(() => _error = 'That firmware is for the ${image.board} board. This Tap Deck has the ${widget.board}.');
      return null;
    }
    final bool? sure = await showDialog<bool>(
      context: context,
      builder: (BuildContext context) => FoxDialog(
        title: 'Install this file?',
        text: '${image.version.isEmpty ? 'It does not say its version' : 'It is version ${image.version}'}. '
            'The Tap Deck has ${widget.version} now, and restarts with the new one.',
        no: 'Cancel',
        yes: 'Install',
      ),
    );
    return sure == true && mounted ? image : null;
  }

  /// Gets the firmware from [file] and sends it to the device.
  Future<void> _send(String step, Future<Uint8List> Function() file) async {
    _show(() {
      _error = null;
      _done = null;
      _step = step;
    });
    widget.onBusy(true);
    bool ok = false;
    try {
      final Uint8List image = await file();
      _show(() {
        _step = 'Installing. Keep the app open and the Tap Deck plugged in.';
        _done = 0;
      });
      await widget.install(image, (double done) => _show(() => _done = done));
      ok = true;
    } on DeckException catch (e) {
      _show(() => _error = e.message);
    } catch (_) {
      _show(() => _error = 'The update did not finish. The old firmware is still there. Try again.');
    }
    _show(() {
      _step = null;
      _installed = ok;
    });
    widget.onBusy(false);
    if (ok) {
      widget.onInstalled();
    }
  }

  @override
  Widget build(BuildContext context) {
    super.build(context);
    final FirmwareRelease? latest = _latest;
    final String? step = _step;
    final String? error = _error;
    final double? done = _done;
    final bool newer = latest != null && FirmwareFeed.isNewer(latest.version, widget.version);

    final String text;
    if (_installed) {
      text = 'Updated. The Tap Deck restarts by itself.';
    } else if (step != null) {
      text = step;
    } else if (widget.board.isEmpty) {
      text = 'This firmware cannot update itself yet. Install the new one once over USB: '
          'juano2310.github.io/tap_deck/install';
    } else if (latest == null) {
      text = error == null ? 'Looking for a new version.' : 'The latest version is not known.';
    } else if (newer) {
      text = 'Version ${latest.version} is available.';
    } else {
      text = 'This is the latest version.';
    }

    return Column(
      crossAxisAlignment: CrossAxisAlignment.stretch,
      children: <Widget>[
        SectionLabel('Firmware', trailing: widget.version),
        const SizedBox(height: 18),
        BodyText(text),
        if (step != null)
          Padding(
            padding: const EdgeInsets.fromLTRB(FoxSpace.page, 0, FoxSpace.page, 24),
            child: LinearProgressIndicator(value: done, minHeight: 2),
          ),
        if (error != null) AlertStrip(message: error, onDismiss: () => setState(() => _error = null)),
        if (!_installed && !_busy && widget.board.isNotEmpty)
          ActionBar(children: <Widget>[
            if (latest != null && newer)
              FoxButton(label: 'Update', filled: true, onPressed: () => _install(latest))
            else
              FoxButton(label: 'Check again', onPressed: _check),
            FoxButton(label: 'From a file', onPressed: _fromFile),
          ]),
        const SizedBox(height: 14),
      ],
    );
  }
}
