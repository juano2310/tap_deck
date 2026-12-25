import 'dart:async';

import 'package:flutter/material.dart';

import '../app_controller.dart';
import '../model/album.dart';
import '../services/deck_client.dart';
import '../services/phone_nfc_stub.dart' if (dart.library.io) '../services/phone_nfc_mobile.dart';
import '../theme/fox_theme.dart';
import '../widgets/fox_widgets.dart';

enum _Step { choose, waitingPhone, waitingDeck, done, failed }

/// Writes the album's link to a card, with the phone's NFC or with the device's reader.
class ProgramScreen extends StatefulWidget {
  const ProgramScreen({super.key, required this.controller, required this.album});

  final AppController controller;
  final Album album;

  @override
  State<ProgramScreen> createState() => _ProgramScreenState();
}

class _ProgramScreenState extends State<ProgramScreen> {
  _Step _step = _Step.choose;
  bool _phone = false;
  String _message = '';
  Timer? _poll;
  DateTime? _deadline;

  @override
  void initState() {
    super.initState();
    phoneNfcAvailable().then((bool ok) {
      if (mounted) {
        setState(() => _phone = ok);
      }
    });
  }

  @override
  void dispose() {
    _poll?.cancel();
    if (_step == _Step.waitingPhone) {
      cancelPhoneWrite();
    } else if (_step == _Step.waitingDeck) {
      widget.controller.client.cancelWrite().catchError((Object _) {});
    }
    super.dispose();
  }

  void _finish(bool ok, String message) {
    _poll?.cancel();
    if (mounted) {
      setState(() {
        _step = ok ? _Step.done : _Step.failed;
        _message = message;
      });
    }
  }

  Future<void> _withPhone() async {
    setState(() => _step = _Step.waitingPhone);
    try {
      await writeLinkWithPhone(widget.album.link);
      _finish(true, '${widget.album.service.label} ${widget.album.kind}');
    } catch (e) {
      _finish(false, e.toString());
    }
  }

  Future<void> _withDeck() async {
    final DeckClient client = widget.controller.client;
    setState(() => _step = _Step.waitingDeck);
    try {
      await client.armWrite(widget.album.link);
    } on DeckException catch (e) {
      _finish(false, e.message);
      return;
    }
    _deadline = DateTime.now().add(const Duration(seconds: 90));
    _poll = Timer.periodic(const Duration(milliseconds: 800), (Timer t) async {
      try {
        final DeckStatus status = await client.status();
        if (status.writeState == 'done') {
          _finish(true, status.writeMessage);
        } else if (status.writeState == 'failed') {
          _finish(false, status.writeMessage);
        } else if (DateTime.now().isAfter(_deadline!)) {
          await client.cancelWrite();
          _finish(false, 'No card was placed on the pad.');
        }
      } on DeckException catch (e) {
        _finish(false, e.message);
      }
    });
  }

  Future<void> _cancel() async {
    _poll?.cancel();
    if (_step == _Step.waitingPhone) {
      await cancelPhoneWrite();
    } else if (_step == _Step.waitingDeck) {
      try {
        await widget.controller.client.cancelWrite();
      } on DeckException catch (_) {
        // The device is gone; nothing left to cancel.
      }
    }
    if (mounted) {
      setState(() => _step = _Step.choose);
    }
  }

  @override
  Widget build(BuildContext context) {
    final DeckStatus? deck = widget.controller.deck;
    final bool waiting = _step == _Step.waitingPhone || _step == _Step.waitingDeck;
    final List<Widget> body = <Widget>[];
    Widget? footer;

    switch (_step) {
      case _Step.choose:
        body.add(const Headline('Program a card.'));
        body.add(BodyText('${widget.album.title}. Use a blank NTAG213, 215 or 216 card.'));
        body.add(const SectionLabel('Write with'));
        int index = 0;
        if (_phone) {
          index += 1;
          body.add(IndexRow(index: index, title: 'This phone', detail: 'Hold the card to the phone', onTap: _withPhone));
          body.add(const Hairline());
        }
        index += 1;
        body.add(IndexRow(
          index: index,
          title: 'The Tap Deck',
          detail: deck == null ? 'Device offline' : 'Place the card on its pad',
          onTap: deck == null ? null : _withDeck,
        ));
        body.add(const Hairline());
      case _Step.waitingPhone:
      case _Step.waitingDeck:
        body.add(Padding(
          padding: const EdgeInsets.fromLTRB(FoxSpace.page, 40, FoxSpace.page, 24),
          child: Text(
            _step == _Step.waitingPhone ? 'Hold the card to the phone.' : 'Place a card on the pad.',
            style: FoxText.title,
          ),
        ));
        body.add(const LinearProgressIndicator(minHeight: 1));
        footer = ActionBar(children: <Widget>[FoxButton(label: 'Cancel', onPressed: _cancel)]);
      case _Step.done:
      case _Step.failed:
        final bool ok = _step == _Step.done;
        body.add(Padding(
          padding: const EdgeInsets.fromLTRB(FoxSpace.page, 40, FoxSpace.page, 0),
          child: Align(
            alignment: Alignment.centerLeft,
            child: StatusTag(label: ok ? 'Done' : 'Failed', color: ok ? FoxColors.ok : FoxColors.alert),
          ),
        ));
        body.add(Headline(ok ? 'Card written.' : 'Not written.'));
        body.add(Padding(
          padding: const EdgeInsets.symmetric(horizontal: FoxSpace.page),
          child: Text(_message, style: FoxText.mono.copyWith(color: ok ? FoxColors.text : FoxColors.alert)),
        ));
        footer = ActionBar(children: <Widget>[
          FoxButton(label: ok ? 'Another card' : 'Try again', onPressed: () => setState(() => _step = _Step.choose)),
          FoxButton(label: 'Done', filled: true, onPressed: () => Navigator.of(context).pop()),
        ]);
    }

    return FoxPage(
      top: FoxTopBar(
        left: Align(
          alignment: Alignment.centerLeft,
          child: FoxTextAction(label: 'Back', onTap: waiting ? null : () => Navigator.of(context).pop()),
        ),
      ),
      body: ListView(children: body),
      footer: footer,
    );
  }
}
