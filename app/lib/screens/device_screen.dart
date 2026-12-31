import 'dart:async';
import 'dart:typed_data';

import 'package:flutter/material.dart';

import '../app_controller.dart';
import '../services/deck_client.dart';
import '../theme/fox_theme.dart';
import '../widgets/firmware_section.dart';
import '../widgets/fox_pane.dart';
import '../widgets/fox_widgets.dart';
import 'bluetooth_screen.dart';

/// The device: where it is, what it is playing and how loud, which room it plays in, its firmware and its Wi-Fi.
class DeviceScreen extends StatefulWidget {
  const DeviceScreen({super.key, required this.controller, this.update = false});

  final AppController controller;

  /// Opened to update the firmware: that is at the top then, and starts by itself.
  final bool update;

  @override
  State<DeviceScreen> createState() => _DeviceScreenState();
}

class _DeviceScreenState extends State<DeviceScreen> {
  late final TextEditingController _host = TextEditingController(text: widget.controller.host);
  final TextEditingController _ssid = TextEditingController();
  final TextEditingController _pass = TextEditingController();
  final TextEditingController _mister = TextEditingController();

  /// What is chosen under "Use for", null while it is what the device has.
  String? _use;
  bool _misterFilled = false;

  /// Stop was tapped once. Zaparoo does not save first, so it takes a second tap.
  bool _sure = false;

  /// The volume chosen here, until the device has it too. Null: the one the device tells.
  int? _volume;
  bool _sliding = false;
  bool _sendingVolume = false;
  List<DeckRoom> _rooms = <DeckRoom>[];
  String? _error;
  String? _note;
  bool _updating = false;
  late bool _startUpdate = widget.update;

  // The firmware section keeps its place in an update when the screen changes between one
  // column and two. A new version gets a new key, which starts the section afresh.
  GlobalKey _firmware = GlobalKey();
  String _firmwareOf = '';

  @override
  void initState() {
    super.initState();
    _loadRooms();
  }

  @override
  void dispose() {
    if (_updating) {
      scheduleMicrotask(() => widget.controller.pausePolling(false));
    }
    _host.dispose();
    _ssid.dispose();
    _pass.dispose();
    _mister.dispose();
    super.dispose();
  }

  Future<void> _run(Future<void> Function() action, {String? note}) async {
    setState(() {
      _error = null;
      _note = null;
    });
    try {
      await action();
      if (mounted && note != null) {
        setState(() => _note = note);
      }
    } on DeckException catch (e) {
      if (mounted) {
        setState(() => _error = e.message);
      }
    }
  }

  Future<void> _loadRooms() async {
    try {
      final List<DeckRoom> rooms = await widget.controller.client.rooms();
      if (mounted) {
        setState(() => _rooms = rooms);
      }
    } on DeckException catch (_) {
      // Shown as "offline" by the status tag.
    }
  }

  Future<void> _connect() async {
    await widget.controller.setHost(_host.text);
    await _loadRooms();
  }

  Future<void> _pick(DeckRoom room) async {
    await _run(() => widget.controller.client.selectRoom(room.uuid));
    await widget.controller.refreshDeck();
    await _loadRooms();
  }

  Future<void> _stopGame(DeckClient client) async {
    if (!_sure) {
      setState(() => _sure = true);
      return;
    }
    setState(() => _sure = false);
    await _run(client.stopGame);
    await widget.controller.refreshDeck();
  }

  Future<void> _show(DeckClient client, {required bool game}) async {
    await _run(() => client.showOnScreen(game: game));
    await widget.controller.refreshDeck();
  }

  /// Sends the volume while the handle moves, one request at a time: what it passed meanwhile is left out.
  Future<void> _sendVolume(DeckClient client) async {
    if (_sendingVolume) {
      return; // the loop below sends it
    }
    _sendingVolume = true;
    int? sent;
    while (mounted && _volume != null) {
      final int level = _volume!;
      if (level != sent) {
        sent = level;
        await _run(() => client.setVolume(level));
        if (_error != null) {
          break;
        }
      } else if (_sliding) {
        break; // the handle rests under the finger
      } else {
        await widget.controller.refreshDeck();
        if (mounted && !_sliding && _volume == sent) {
          setState(() => _volume = null);
        }
      }
    }
    _sendingVolume = false;
    if (mounted && !_sliding && _volume != null) {
      setState(() => _volume = null);
    }
  }

  Future<void> _setShuffle(DeckClient client, {required bool on}) async {
    await _run(() => client.setShuffle(on: on));
    await widget.controller.refreshDeck();
  }

  Future<void> _setBrightness(DeckClient client, String level) async {
    await _run(() => client.setBrightness(level));
    await widget.controller.refreshDeck();
  }

  Future<void> _saveUse(DeckClient client, String use) async {
    final String address = DeckClient.cleanHost(_mister.text);
    if (use != 'music' && address.isEmpty) {
      setState(() => _error = 'Enter the address of the MiSTer first.');
      return;
    }
    await _run(() => client.setUse(use, address), note: 'Saved. The device restarts.');
    if (_error == null && mounted) {
      setState(() => _use = null);
    }
  }

  void _setUpdating(bool updating) {
    widget.controller.pausePolling(updating);
    if (mounted) {
      setState(() => _updating = updating);
    }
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

  @override
  Widget build(BuildContext context) {
    return ListenableBuilder(
      listenable: widget.controller,
      builder: (BuildContext context, Widget? child) {
        final DeckStatus? deck = widget.controller.deck;
        final String? error = _error ?? (deck == null ? widget.controller.deckError : null);
        final String? note = _note;
        final DeckClient client = widget.controller.client;
        if (deck == null) {
          _sliding = false; // the handle went away with the device
          _volume = null;
        }

        // In one column: [lead], [play], [trail]. In two, [play] stands beside the others.
        final List<Widget> lead = <Widget>[
          Headline(deck == null ? 'Tap Deck.' : (deck.setupMode ? 'Join Wi-Fi.' : 'Tap Deck.')),
          if (!widget.controller.bluetoothOnly) ...<Widget>[
            const SectionLabel('Address'),
            Padding(
              padding: const EdgeInsets.fromLTRB(FoxSpace.page, 18, FoxSpace.page, 18),
              child: FoxField(controller: _host, hint: 'tapdeck.local', onSubmitted: (String v) => _connect()),
            ),
          ],
          ActionBar(children: <Widget>[
            if (!widget.controller.bluetoothOnly) FoxButton(label: 'Connect', onPressed: _updating ? null : _connect),
            FoxButton(
              label: 'Bluetooth',
              filled: widget.controller.bluetoothOnly,
              onPressed: _updating
                  ? null
                  : () => Navigator.of(context).push(FoxFadeRoute<void>(const BluetoothScreen())),
            ),
          ]),
        ];
        final List<Widget> play = <Widget>[];
        final List<Widget> trail = <Widget>[];

        if (deck != null) {
          if (deck.version != _firmwareOf) {
            _firmwareOf = deck.version;
            _firmware = GlobalKey();
          }
          lead.addAll(<Widget>[
            const SizedBox(height: 14),
            const SectionLabel('Device'),
            _value('Address', deck.ip.isEmpty ? '192.168.4.1' : deck.ip),
            _value('Network', deck.setupMode ? 'Setup network' : deck.network),
            _value('Card reader', deck.readerFound ? 'Found' : 'Not answering'),
            _value('Speakers', deck.speakersFound ? 'Found' : 'None found yet'),
            const SizedBox(height: 32),
          ]);
          final Widget firmware = FirmwareSection(
            key: _firmware,
            board: deck.board,
            version: deck.version,
            feed: widget.controller.feed,
            install: (Uint8List image, void Function(double done) onProgress) => client.update(image, onProgress),
            onBusy: _setUpdating,
            onInstalled: () {},
            startNow: _startUpdate,
          );
          _startUpdate = false; // once: not again when the device comes back
          lead.insert(widget.update ? 1 : lead.length, firmware);

          if (!deck.gameRunning) {
            _sure = false;
          }
          if (!deck.setupMode && deck.gameRunning) {
            play.addAll(<Widget>[
              const SectionLabel('Game', trailing: 'running'),
              Padding(
                padding: const EdgeInsets.fromLTRB(FoxSpace.page, 18, FoxSpace.page, 0),
                child: Text(deck.gameTitle, style: FoxText.row, maxLines: 2),
              ),
              if (deck.gameSystem.isNotEmpty)
                Padding(
                  padding: const EdgeInsets.fromLTRB(FoxSpace.page, 4, FoxSpace.page, 0),
                  child: FoxLabel(deck.gameSystem),
                ),
              ActionBar(children: <Widget>[
                FoxButton(label: _sure ? 'Stop without saving?' : 'Stop game', onPressed: () => _stopGame(client)),
              ]),
              const SizedBox(height: 14),
            ]);
            if (deck.gameInFront != null && deck.title.isNotEmpty && deck.playState != 'stopped') {
              play.addAll(<Widget>[
                const SectionLabel('On its screen'),
                FoxChoice<bool>(
                  options: const <bool, String>{true: 'Game', false: 'Music'},
                  value: deck.gameInFront!,
                  onChanged: (bool game) => _show(client, game: game),
                ),
                const Hairline(),
                const SizedBox(height: 32),
              ]);
            }
          }
          if (!deck.setupMode && deck.use != 'games') {
            final bool playing = deck.playState == 'playing';
            final int? told = deck.volume;
            final int? volume = _volume ?? (told == null || told < 0 ? null : told);
            play.addAll(<Widget>[
              SectionLabel('Now playing', trailing: deck.playState),
              Padding(
                padding: const EdgeInsets.fromLTRB(FoxSpace.page, 18, FoxSpace.page, 0),
                child: Text(deck.title.isEmpty ? 'Nothing playing' : deck.title, style: FoxText.row, maxLines: 2),
              ),
              if (deck.artist.isNotEmpty)
                Padding(
                  padding: const EdgeInsets.fromLTRB(FoxSpace.page, 4, FoxSpace.page, 0),
                  child: FoxLabel(deck.artist),
                ),
              ActionBar(children: <Widget>[
                FoxButton(label: 'Previous', onPressed: () => _run(() => client.transport('previous'))),
                FoxButton(
                  label: playing ? 'Pause' : 'Play',
                  onPressed: () => _run(() => client.transport(playing ? 'pause' : 'play')),
                ),
                FoxButton(label: 'Next', onPressed: () => _run(() => client.transport('next'))),
              ]),
              const SizedBox(height: 14),
              if (deck.shuffle != null) ...<Widget>[
                const SectionLabel('Shuffle'),
                FoxChoice<bool>(
                  options: const <bool, String>{false: 'Off', true: 'On'},
                  value: deck.shuffle!,
                  onChanged: (bool on) => _setShuffle(client, on: on),
                ),
                const Hairline(),
                const SizedBox(height: 32),
              ],
              if (told != null) ...<Widget>[
                SectionLabel('Volume', trailing: volume?.toString()),
                Padding(
                  padding: const EdgeInsets.symmetric(vertical: 6),
                  child: FoxSlider(
                    label: 'Volume',
                    value: volume,
                    onChanged: (int level) {
                      _sliding = true;
                      setState(() => _volume = level);
                      _sendVolume(client);
                    },
                    onChangeEnd: () {
                      _sliding = false;
                      if (_volume != null) {
                        _sendVolume(client);
                      }
                    },
                  ),
                ),
                const SizedBox(height: 14),
              ],
              const SectionLabel('Room'),
            ]);
            if (_rooms.isEmpty) {
              play.add(const Padding(
                padding: EdgeInsets.only(top: FoxSpace.rowV),
                child: BodyText('No speakers found yet.'),
              ));
            }
            for (int i = 0; i < _rooms.length; i++) {
              final DeckRoom room = _rooms[i];
              play.add(IndexRow(
                index: i + 1,
                title: room.name,
                detail: room.selected ? 'Plays here' : null,
                trailing: room.selected ? '\u2022' : '\u2192',
                onTap: () => _pick(room),
              ));
              play.add(const Hairline());
            }
            play.add(const SizedBox(height: 32));
          }

          if (!deck.setupMode && deck.brightness.isNotEmpty) {
            trail.addAll(<Widget>[
              const SectionLabel('Screen brightness'),
              FoxChoice<String>(
                options: const <String, String>{'high': 'High', 'medium': 'Medium', 'low': 'Low', 'night': 'Night'},
                value: deck.brightness,
                onChanged: (String level) => _setBrightness(client, level),
              ),
              const Hairline(),
              const SizedBox(height: 32),
            ]);
          }
          if (!deck.setupMode && deck.use.isNotEmpty) {
            if (!_misterFilled) {
              _misterFilled = true; // the field is not on the screen yet
              _mister.text = deck.mister;
            }
            final String use = _use ?? deck.use;
            trail.addAll(<Widget>[
              SectionLabel(
                'Use for',
                trailing: deck.use == 'music' ? null : (deck.misterConnected ? 'MiSTer found' : 'MiSTer not answering'),
              ),
              FoxChoice<String>(
                options: const <String, String>{'music': 'Music', 'games': 'Games', 'both': 'Both'},
                value: use,
                onChanged: (String choice) => setState(() => _use = choice),
              ),
              const Hairline(),
              if (use != 'music')
                Padding(
                  padding: const EdgeInsets.fromLTRB(FoxSpace.page, 18, FoxSpace.page, 0),
                  child: FoxField(controller: _mister, hint: 'MiSTer address, like mister.local'),
                ),
              ActionBar(children: <Widget>[
                FoxButton(label: 'Save', onPressed: _updating ? null : () => _saveUse(client, use)),
              ]),
              const SizedBox(height: 14),
            ]);
          }
          trail.addAll(<Widget>[
            const SectionLabel('Wi-Fi'),
            Padding(
              padding: const EdgeInsets.fromLTRB(FoxSpace.page, 18, FoxSpace.page, 18),
              child: FoxField(controller: _ssid, hint: 'Network name'),
            ),
            Padding(
              padding: const EdgeInsets.fromLTRB(FoxSpace.page, 0, FoxSpace.page, 18),
              child: FoxField(controller: _pass, hint: 'Password', obscure: true),
            ),
            ActionBar(children: <Widget>[
              FoxButton(
                label: 'Join',
                onPressed: () => _run(
                  () => client.joinWifi(_ssid.text.trim(), _pass.text),
                  note: 'Saved. The device restarts and joins the network.',
                ),
              ),
            ]),
          ]);
        } else if (!widget.controller.bluetoothOnly) {
          trail.add(const BodyText(
            'The address is on the device\u2019s screen. A new device is set up over Bluetooth, or on its own network: join TapDeck-Setup, then connect to 192.168.4.1.',
          ));
        }

        if (note != null) {
          trail.add(BodyText(note));
        }
        if (error != null) {
          trail.add(AlertStrip(message: error, onDismiss: () => setState(() => _error = null)));
        }

        return PopScope(
          canPop: !_updating,
          child: FoxPage(
            measure: double.infinity,
            top: FoxTopBar(
              left: FoxBack(enabled: !_updating),
              right: Padding(
                padding: const EdgeInsets.symmetric(horizontal: 4),
                child: StatusTag(
                  label: deck == null ? 'Offline' : (deck.setupMode ? 'Setup' : 'Linked'),
                  color: deck == null ? FoxColors.faint : (deck.setupMode ? FoxColors.alert : FoxColors.ok),
                ),
              ),
            ),
            // The second column starts level with the first section, under the headline.
            body: FoxColumns(lead: lead, side: play, trail: trail, sideTop: const Headline(' ')),
          ),
        );
      },
    );
  }
}
