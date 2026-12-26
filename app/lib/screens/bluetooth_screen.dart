import 'dart:async';
import 'dart:typed_data';

import 'package:flutter/material.dart';

import '../services/deck_ble.dart';
import '../services/deck_client.dart';
import '../services/deck_radio.dart';
import '../services/firmware_feed.dart';
import '../theme/fox_theme.dart';
import '../widgets/firmware_section.dart';
import '../widgets/fox_pane.dart';
import '../widgets/fox_widgets.dart';

/// The device over Bluetooth: choose its Wi-Fi and update its firmware, with no network needed.
class BluetoothScreen extends StatefulWidget {
  const BluetoothScreen({super.key, this.radio = const UniversalDeckRadio(), this.feed});

  final DeckRadio radio;
  final FirmwareFeed? feed;

  @override
  State<BluetoothScreen> createState() => _BluetoothScreenState();
}

class _BluetoothScreenState extends State<BluetoothScreen> {
  final TextEditingController _ssid = TextEditingController();
  final TextEditingController _pass = TextEditingController();

  StreamSubscription<List<FoundDeck>>? _scan;
  List<FoundDeck> _found = <FoundDeck>[];
  bool _searched = false;
  bool _connecting = false;
  DeckBle? _deck;
  DeckBleStatus? _status;
  List<WifiNetwork> _networks = <WifiNetwork>[];
  bool _listing = false;
  bool _joining = false;
  bool _updating = false;
  bool _restarting = false;
  String? _error;
  String? _note;

  // Keeps the firmware section's place in an update when the screen changes between one
  // column and two.
  final GlobalKey _firmware = GlobalKey();

  @override
  void dispose() {
    unawaited(_scan?.cancel());
    unawaited(_deck?.close());
    _ssid.dispose();
    _pass.dispose();
    super.dispose();
  }

  void _show(VoidCallback change) {
    if (mounted) {
      setState(change);
    }
  }

  Future<void> _find() async {
    _show(() {
      _error = null;
      _note = null;
      _found = <FoundDeck>[];
      _searched = false;
    });
    if (widget.radio.hasPicker) {
      try {
        final FoundDeck? deck = await widget.radio.pick();
        if (deck != null && mounted) {
          await _connect(deck);
        }
      } on DeckException catch (e) {
        _show(() => _error = e.message);
      }
      return;
    }
    await _scan?.cancel();
    if (!mounted) {
      return;
    }
    final StreamSubscription<List<FoundDeck>> scan = widget.radio.scan().listen(
      (List<FoundDeck> found) => _show(() => _found = found),
      onError: (Object e) => _show(() => _error = e is DeckException ? e.message : 'Could not look for the Tap Deck.'),
      onDone: () => _show(() {
        _scan = null;
        _searched = true;
      }),
    );
    _show(() => _scan = scan);
  }

  Future<void> _connect(FoundDeck found) async {
    await _scan?.cancel();
    _show(() {
      _scan = null;
      _connecting = true;
      _error = null;
    });
    DeckBle? deck;
    try {
      final DeckLink link = await widget.radio.connect(found.id);
      deck = DeckBle(link);
      final DeckBleStatus status = await deck.status();
      if (!mounted) {
        await deck.close();
        return;
      }
      final DeckBle open = deck;
      unawaited(link.closed.then((_) => _dropped(open)));
      setState(() {
        _deck = open;
        _status = status;
        _connecting = false;
        _restarting = false;
        _ssid.text = status.network;
      });
      if (!status.online) {
        await _listNetworks();
      }
    } on DeckException catch (e) {
      if (_deck == null) {
        await deck?.close();
      }
      _show(() {
        _connecting = false;
        _error = e.message;
      });
    }
  }

  void _dropped(DeckBle deck) {
    if (!mounted || !identical(_deck, deck)) {
      return;
    }
    setState(() {
      _deck = null;
      _status = null;
      _networks = <WifiNetwork>[];
      _found = <FoundDeck>[];
      _searched = false;
      _updating = false;
      if (_restarting) {
        _note ??= 'The Tap Deck is restarting.';
      } else {
        _error = 'The Bluetooth connection was lost.';
      }
    });
    unawaited(deck.close());
  }

  Future<void> _listNetworks() async {
    final DeckBle? deck = _deck;
    if (deck == null) {
      return;
    }
    _show(() {
      _listing = true;
      _error = null;
    });
    try {
      final List<WifiNetwork> networks = await deck.networks();
      _show(() => _networks = networks);
    } on DeckException catch (e) {
      _show(() => _error = e.message);
    }
    _show(() => _listing = false);
  }

  Future<void> _join() async {
    final DeckBle? deck = _deck;
    if (deck == null) {
      return;
    }
    _show(() {
      _error = null;
      _joining = true;
      _restarting = true;
    });
    try {
      await deck.joinWifi(_ssid.text, _pass.text);
      _show(() => _note = 'Saved. The Tap Deck restarts and joins the network. If its screen shows the setup page, the password was wrong.');
      _pass.clear();
    } on DeckException catch (e) {
      _show(() {
        _restarting = false;
        _error = e.message;
      });
    }
    _show(() => _joining = false);
  }

  Widget _value(String name, String value) {
    return Padding(
      padding: const EdgeInsets.fromLTRB(FoxSpace.page, 12, FoxSpace.page, 0),
      child: Row(
        children: <Widget>[
          SizedBox(width: 110, child: FoxLabel(name)),
          Expanded(child: Text(value, style: FoxText.mono, maxLines: 1, overflow: TextOverflow.ellipsis)),
        ],
      ),
    );
  }

  List<Widget> _searchRows() {
    final bool scanning = _scan != null;
    return <Widget>[
      const Headline('Bluetooth.'),
      BodyText(
        _connecting
            ? 'Connecting. The first time, type the six digits on the Tap Deck\u2019s screen when you are asked for them.'
            : 'Set the Wi-Fi and update the firmware from here, even when the Tap Deck is not on a network.',
      ),
      if (!_connecting && _found.isNotEmpty) const SectionLabel('Found'),
      if (!_connecting)
        for (int i = 0; i < _found.length; i++) ...<Widget>[
          IndexRow(
            index: i + 1,
            title: _found[i].name,
            detail: _found[i].signal == null ? null : '${_found[i].signal} dBm',
            onTap: () => _connect(_found[i]),
          ),
          const Hairline(),
        ],
      if (!_connecting && _searched && _found.isEmpty)
        const BodyText('No Tap Deck found. Make sure it is on, close by, and has firmware 0.2.0 or newer.'),
      if (!_connecting)
        ActionBar(children: <Widget>[
          FoxButton(
            label: scanning ? 'Looking' : (_searched ? 'Look again' : 'Find Tap Deck'),
            filled: true,
            onPressed: scanning ? null : _find,
          ),
        ]),
    ];
  }

  /// The device and its firmware.
  List<Widget> _deckRows(DeckBle deck, DeckBleStatus status) {
    return <Widget>[
      const Headline('Tap Deck.'),
      const SectionLabel('Device'),
      _value('Board', status.board),
      _value('Network', status.online ? status.network : 'Not connected'),
      if (status.ip.isNotEmpty) _value('Address', status.ip),
      const SizedBox(height: 32),
      FirmwareSection(
        key: _firmware,
        board: status.board,
        version: status.version,
        feed: widget.feed,
        install: (Uint8List image, void Function(double done) onProgress) async {
          _restarting = true;
          try {
            await deck.update(image, onProgress);
            _note = 'Updated. The Tap Deck is restarting. Find it again to see the new version.';
          } catch (_) {
            _restarting = false;
            rethrow;
          }
        },
        onBusy: (bool busy) => _show(() => _updating = busy),
        onInstalled: () {},
      ),
    ];
  }

  /// The networks the device sees, and the one to join.
  List<Widget> _wifiRows() {
    return <Widget>[
      SectionLabel('Wi-Fi', trailing: _listing ? 'Looking' : null),
      for (int i = 0; i < _networks.length; i++) ...<Widget>[
        IndexRow(
          index: i + 1,
          title: _networks[i].name,
          detail: '${_networks[i].locked ? 'Password' : 'Open'} \u00B7 ${_networks[i].signal} dBm',
          trailing: _networks[i].name == _ssid.text ? '\u2022' : '\u2192',
          onTap: _updating ? null : () => setState(() => _ssid.text = _networks[i].name),
        ),
        const Hairline(),
      ],
      Padding(
        padding: const EdgeInsets.fromLTRB(FoxSpace.page, 18, FoxSpace.page, 18),
        child: FoxField(controller: _ssid, hint: 'Network name', onChanged: (String v) => setState(() {})),
      ),
      Padding(
        padding: const EdgeInsets.fromLTRB(FoxSpace.page, 0, FoxSpace.page, 18),
        child: FoxField(controller: _pass, hint: 'Password', obscure: true),
      ),
      ActionBar(children: <Widget>[
        FoxButton(label: 'List networks', onPressed: _listing || _joining || _updating ? null : _listNetworks),
        FoxButton(label: 'Join', onPressed: _listing || _joining || _updating || _ssid.text.isEmpty ? null : _join),
      ]),
    ];
  }

  @override
  Widget build(BuildContext context) {
    final DeckBle? deck = _deck;
    final DeckBleStatus? status = _status;
    final bool linked = deck != null && status != null;
    final String? note = _note;
    final String? error = _error;
    return PopScope(
      canPop: !_updating,
      child: FoxPage(
        measure: double.infinity,
        top: FoxTopBar(
          busy: _connecting || _scan != null || _listing || _joining,
          left: FoxBack(enabled: !_updating),
          right: Padding(
            padding: const EdgeInsets.symmetric(horizontal: 4),
            child: StatusTag(
              label: linked ? 'Linked' : (_connecting ? 'Connecting' : 'Not linked'),
              color: linked ? FoxColors.ok : FoxColors.faint,
            ),
          ),
        ),
        body: FoxColumns(
          lead: linked ? _deckRows(deck, status) : _searchRows(),
          side: linked ? _wifiRows() : const <Widget>[],
          trail: <Widget>[
            if (note != null) BodyText(note),
            if (error != null) AlertStrip(message: error, onDismiss: () => setState(() => _error = null)),
          ],
          // The second column starts level with the first section, under the headline.
          sideTop: const Headline(' '),
        ),
      ),
    );
  }
}
