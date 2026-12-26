import 'dart:math' as math;

import 'package:flutter/material.dart';

import '../theme/fox_theme.dart';
import 'fox_widgets.dart';

/// Tells the screens how the app is laid out: one screen at a time, or, on a wide screen,
/// the card list with the open screen in a pane beside it.
class FoxPane extends InheritedWidget {
  const FoxPane({super.key, required this.wide, required this.first, required super.child});

  /// True when the card list stands beside the open screen.
  final bool wide;

  /// The screen that was opened from the card list, null when none is open.
  final Route<dynamic>? first;

  static FoxPane? maybeOf(BuildContext context) => context.dependOnInheritedWidgetOfExactType<FoxPane>();

  @override
  bool updateShouldNotify(FoxPane oldWidget) => wide != oldWidget.wide || !identical(first, oldWidget.first);
}

/// Leaves the screen, from the left of the top bar. Beside the card list, the first screen
/// of the pane has nothing to go back to, so there it says "Close".
class FoxBack extends StatelessWidget {
  const FoxBack({super.key, this.enabled = true});

  final bool enabled;

  @override
  Widget build(BuildContext context) {
    final FoxPane? pane = FoxPane.maybeOf(context);
    final bool first = pane != null && pane.wide && identical(pane.first, ModalRoute.of(context));
    return FoxTextAction(
      label: first ? 'Close' : 'Back',
      onTap: enabled ? () => Navigator.of(context).pop() : null,
    );
  }
}

/// The rows of a screen that has enough for two columns.
///
/// In one column the order is [lead], [side], [trail]. From [breakAt] on, [side] moves to a
/// second column, under [sideTop], and each column scrolls by itself.
class FoxColumns extends StatelessWidget {
  const FoxColumns({
    super.key,
    required this.lead,
    required this.side,
    this.trail = const <Widget>[],
    this.sideTop = const SizedBox.shrink(),
    this.breakAt = 760,
    this.leadShare = 0.5,
    this.leadMax = FoxSpace.measure,
  });

  final List<Widget> lead;
  final List<Widget> side;
  final List<Widget> trail;

  /// Stands above [side] in its own column, to line it up with the first column.
  final Widget sideTop;

  /// The narrowest pane that gets two columns.
  final double breakAt;

  /// How much of the width the first column takes, up to [leadMax].
  final double leadShare;
  final double leadMax;

  @override
  Widget build(BuildContext context) {
    return LayoutBuilder(
      builder: (BuildContext context, BoxConstraints box) {
        if (side.isEmpty || box.maxWidth < breakAt) {
          return Align(
            alignment: Alignment.topLeft,
            child: ConstrainedBox(
              constraints: const BoxConstraints(maxWidth: FoxSpace.measure),
              child: ListView(children: <Widget>[...lead, ...side, ...trail]),
            ),
          );
        }
        final double first = math.min(leadMax, (box.maxWidth * leadShare).floorToDouble());
        final double second = math.min(FoxSpace.measure, box.maxWidth - first - 1);
        return Row(
          crossAxisAlignment: CrossAxisAlignment.stretch,
          children: <Widget>[
            SizedBox(width: first, child: ListView(children: <Widget>[...lead, ...trail])),
            const VerticalHairline(),
            // Not the screen's main list: two lists cannot share its scroll position.
            SizedBox(width: second, child: ListView(primary: false, children: <Widget>[sideTop, ...side])),
          ],
        );
      },
    );
  }
}
