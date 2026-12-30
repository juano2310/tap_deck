import 'dart:typed_data';

import 'package:flutter/material.dart';

import '../theme/fox_theme.dart';

/// One-pixel horizontal rule.
class Hairline extends StatelessWidget {
  const Hairline({super.key});

  @override
  Widget build(BuildContext context) {
    return Container(height: 1, color: FoxColors.line);
  }
}

/// One-pixel vertical rule, between columns.
class VerticalHairline extends StatelessWidget {
  const VerticalHairline({super.key});

  @override
  Widget build(BuildContext context) {
    return Container(width: 1, color: FoxColors.line);
  }
}

/// Small uppercase monospace label.
class FoxLabel extends StatelessWidget {
  const FoxLabel(this.text, {super.key, this.color = FoxColors.muted});

  final String text;
  final Color color;

  @override
  Widget build(BuildContext context) {
    return Text(
      text.toUpperCase(),
      maxLines: 1,
      overflow: TextOverflow.ellipsis,
      style: FoxText.label.copyWith(color: color),
    );
  }
}

/// A label that can be tapped (used in the top bar).
class FoxTextAction extends StatelessWidget {
  const FoxTextAction({super.key, required this.label, required this.onTap, this.color = FoxColors.text});

  final String label;
  final VoidCallback? onTap;
  final Color color;

  @override
  Widget build(BuildContext context) {
    return InkWell(
      onTap: onTap,
      child: Padding(
        padding: const EdgeInsets.symmetric(horizontal: 4, vertical: 14),
        child: FoxLabel(label, color: onTap == null ? FoxColors.faint : color),
      ),
    );
  }
}

/// Status dot plus label, e.g. "● LINKED".
class StatusTag extends StatelessWidget {
  const StatusTag({super.key, required this.label, required this.color});

  final String label;
  final Color color;

  @override
  Widget build(BuildContext context) {
    return Row(
      mainAxisSize: MainAxisSize.min,
      children: <Widget>[
        Container(width: 6, height: 6, decoration: BoxDecoration(color: color, shape: BoxShape.circle)),
        const SizedBox(width: 8),
        FoxLabel(label, color: FoxColors.text),
      ],
    );
  }
}

/// Top bar: something on the left, something on the right, a rule below.
/// While [busy], the progress line takes the rule's place.
class FoxTopBar extends StatelessWidget {
  const FoxTopBar({super.key, required this.left, this.right, this.busy = false});

  final Widget left;
  final Widget? right;
  final bool busy;

  @override
  Widget build(BuildContext context) {
    final Widget? trailing = right;
    return Column(
      mainAxisSize: MainAxisSize.min,
      children: <Widget>[
        SizedBox(
          height: 52,
          child: Padding(
            padding: const EdgeInsets.symmetric(horizontal: FoxSpace.page - 4),
            child: Row(
              children: <Widget>[
                Expanded(child: Align(alignment: Alignment.centerLeft, child: left)),
                if (trailing != null) trailing,
              ],
            ),
          ),
        ),
        if (busy) const LinearProgressIndicator(minHeight: 1) else const Hairline(),
      ],
    );
  }
}

/// Opens [page] over the current screen with the 160 ms cross-fade that
/// every screen change uses.
class FoxFadeRoute<T> extends PageRouteBuilder<T> {
  FoxFadeRoute(Widget page, {super.settings})
      : super(
          transitionDuration: const Duration(milliseconds: 160),
          reverseTransitionDuration: const Duration(milliseconds: 160),
          pageBuilder: (BuildContext context, Animation<double> animation, Animation<double> secondary) => page,
          transitionsBuilder: (
            BuildContext context,
            Animation<double> animation,
            Animation<double> secondary,
            Widget child,
          ) =>
              FadeTransition(opacity: animation, child: child),
        );
}

/// The Tap Deck logo: a ring with waves on both sides, as in assets/logo/tapdeck_mark_small.svg.
class FoxMark extends StatelessWidget {
  const FoxMark({super.key, required this.height, this.color = FoxColors.text});

  final double height;
  final Color color;

  @override
  Widget build(BuildContext context) {
    return CustomPaint(size: Size(height * _MarkPainter.w / _MarkPainter.h, height), painter: _MarkPainter(color));
  }
}

class _MarkPainter extends CustomPainter {
  const _MarkPainter(this.color);

  final Color color;

  static const double w = 25.4;
  static const double h = 19.544;

  static final Path _path = Path()
    ..fillType = PathFillType.evenOdd
    ..moveTo(8.800, 9.772)
    ..arcToPoint(const Offset(16.600, 9.772), radius: const Radius.circular(3.900), largeArc: true, clockwise: false)
    ..arcToPoint(const Offset(8.800, 9.772), radius: const Radius.circular(3.900), largeArc: true, clockwise: false)
    ..close()
    ..moveTo(11.400, 9.772)
    ..arcToPoint(const Offset(14.000, 9.772), radius: const Radius.circular(1.300), largeArc: true, clockwise: false)
    ..arcToPoint(const Offset(11.400, 9.772), radius: const Radius.circular(1.300), largeArc: true, clockwise: false)
    ..close()
    ..moveTo(18.254, 3.604)
    ..arcToPoint(const Offset(18.254, 15.940), radius: const Radius.circular(8.300), largeArc: false, clockwise: true)
    ..arcToPoint(const Offset(16.514, 14.008), radius: const Radius.circular(1.300), largeArc: false, clockwise: true)
    ..arcToPoint(const Offset(16.514, 5.536), radius: const Radius.circular(5.700), largeArc: false, clockwise: false)
    ..arcToPoint(const Offset(18.254, 3.604), radius: const Radius.circular(1.300), largeArc: false, clockwise: true)
    ..close()
    ..moveTo(7.146, 3.604)
    ..arcToPoint(const Offset(7.146, 15.940), radius: const Radius.circular(8.300), largeArc: false, clockwise: false)
    ..arcToPoint(const Offset(8.886, 14.008), radius: const Radius.circular(1.300), largeArc: false, clockwise: false)
    ..arcToPoint(const Offset(8.886, 5.536), radius: const Radius.circular(5.700), largeArc: false, clockwise: true)
    ..arcToPoint(const Offset(7.146, 3.604), radius: const Radius.circular(1.300), largeArc: false, clockwise: false)
    ..close()
    ..moveTo(21.198, 0.334)
    ..arcToPoint(const Offset(21.198, 19.210), radius: const Radius.circular(12.700), largeArc: false, clockwise: true)
    ..arcToPoint(const Offset(19.458, 17.278), radius: const Radius.circular(1.300), largeArc: false, clockwise: true)
    ..arcToPoint(const Offset(19.458, 2.266), radius: const Radius.circular(10.100), largeArc: false, clockwise: false)
    ..arcToPoint(const Offset(21.198, 0.334), radius: const Radius.circular(1.300), largeArc: false, clockwise: true)
    ..close()
    ..moveTo(4.202, 0.334)
    ..arcToPoint(const Offset(4.202, 19.210), radius: const Radius.circular(12.700), largeArc: false, clockwise: false)
    ..arcToPoint(const Offset(5.942, 17.278), radius: const Radius.circular(1.300), largeArc: false, clockwise: false)
    ..arcToPoint(const Offset(5.942, 2.266), radius: const Radius.circular(10.100), largeArc: false, clockwise: true)
    ..arcToPoint(const Offset(4.202, 0.334), radius: const Radius.circular(1.300), largeArc: false, clockwise: false)
    ..close();

  @override
  void paint(Canvas canvas, Size size) {
    canvas.scale(size.width / w, size.height / h);
    canvas.drawPath(_path, Paint()..color = color);
  }

  @override
  bool shouldRepaint(_MarkPainter oldDelegate) => oldDelegate.color != color;
}

/// A question over the screen. Pops with true for [yes], false for [no], null for a tap beside it.
class FoxDialog extends StatelessWidget {
  const FoxDialog({super.key, required this.title, required this.text, required this.no, required this.yes});

  final String title;
  final String text;
  final String no;
  final String yes;

  @override
  Widget build(BuildContext context) {
    return Dialog(
      backgroundColor: FoxColors.bg,
      surfaceTintColor: Colors.transparent,
      shape: const RoundedRectangleBorder(side: BorderSide(color: FoxColors.line)),
      child: ConstrainedBox(
        constraints: const BoxConstraints(maxWidth: 400),
        child: Column(
          mainAxisSize: MainAxisSize.min,
          crossAxisAlignment: CrossAxisAlignment.stretch,
          children: <Widget>[
            Padding(
              padding: const EdgeInsets.fromLTRB(FoxSpace.page, 28, FoxSpace.page, 12),
              child: Text(title, style: FoxText.title),
            ),
            BodyText(text),
            const Hairline(),
            ActionBar(children: <Widget>[
              FoxButton(label: no, onPressed: () => Navigator.of(context).pop(false)),
              FoxButton(label: yes, filled: true, onPressed: () => Navigator.of(context).pop(true)),
            ]),
          ],
        ),
      ),
    );
  }
}

/// The product name with the logo before it, shown on the left of the top bar.
class FoxWordmark extends StatelessWidget {
  const FoxWordmark({super.key, this.name = 'TAP DECK'});

  final String name;

  @override
  Widget build(BuildContext context) {
    return Padding(
      padding: const EdgeInsets.symmetric(horizontal: 4),
      child: Row(
        mainAxisSize: MainAxisSize.min,
        children: <Widget>[
          const FoxMark(height: 11), // as tall as the capitals
          const SizedBox(width: 8),
          Flexible(
            child: Text(
              name.toUpperCase(),
              maxLines: 1,
              softWrap: false,
              overflow: TextOverflow.fade,
              style: const TextStyle(
                color: FoxColors.text,
                fontFamily: FoxText.sans,
                fontSize: 15,
                fontWeight: FontWeight.w700,
                letterSpacing: 3.2,
              ),
            ),
          ),
        ],
      ),
    );
  }
}

/// Page frame: top bar, scrolling body, optional fixed footer.
///
/// The bar and the rules run the full width. The body and the footer keep to [measure],
/// the reading column, on the left.
class FoxPage extends StatelessWidget {
  const FoxPage({
    super.key,
    required this.top,
    required this.body,
    this.footer,
    this.measure = FoxSpace.measure,
  });

  final Widget top;
  final Widget body;
  final Widget? footer;

  /// The widest the body gets. A body that lays out its own columns passes infinity.
  final double measure;

  Widget _column(Widget child) {
    return Align(
      alignment: Alignment.topLeft,
      child: ConstrainedBox(constraints: BoxConstraints(maxWidth: measure), child: child),
    );
  }

  @override
  Widget build(BuildContext context) {
    final Widget? bottom = footer;
    return Scaffold(
      backgroundColor: FoxColors.bg,
      body: SafeArea(
        child: Column(
          crossAxisAlignment: CrossAxisAlignment.stretch,
          children: <Widget>[
            top,
            Expanded(child: _column(body)),
            if (bottom != null) const Hairline(),
            if (bottom != null) _column(bottom),
          ],
        ),
      ),
    );
  }
}

/// A small album cover, for a list. A plain square while there is none.
class CoverThumb extends StatelessWidget {
  const CoverThumb(this.url, {super.key});

  final String url;

  static const double size = 56;

  /// The address of a small version, where the host has one: Apple and Deezer write the
  /// size into it. The large one is for printing.
  static String small(String url) => url
      .replaceFirst('1200x1200bb', '200x200bb')
      .replaceFirst(RegExp(r'/1000x1000-'), '/250x250-');

  /// Pictures that came with the card, unpacked once: the list is drawn again every few seconds.
  static final Map<String, Uint8List> _kept = <String, Uint8List>{};

  static Uint8List? _unpack(String url) {
    try {
      return _kept[url] ??= UriData.parse(url).contentAsBytes();
    } on FormatException catch (_) {
      return null;
    }
  }

  @override
  Widget build(BuildContext context) {
    final Uint8List? own = url.startsWith('data:') ? _unpack(url) : null;
    const Widget blank = ColoredBox(color: FoxColors.surface);
    return SizedBox(
      width: size,
      height: size,
      child: own != null
          ? Image.memory(
              own,
              fit: BoxFit.cover,
              gaplessPlayback: true,
              excludeFromSemantics: true,
              errorBuilder: (BuildContext context, Object error, StackTrace? stack) => blank,
            )
          : url.isEmpty || url.startsWith('data:')
          ? blank
          : Image.network(
              small(url),
              fit: BoxFit.cover,
              excludeFromSemantics: true,
              errorBuilder: (BuildContext context, Object error, StackTrace? stack) => blank,
            ),
    );
  }
}

/// Numbered list row: "01  Sub-GHz                →". With [lead], that stands in place
/// of the number.
class IndexRow extends StatelessWidget {
  const IndexRow({
    super.key,
    this.index = 0,
    this.lead,
    required this.title,
    this.detail,
    this.trailing = '→',
    this.selected = false,
    this.onTap,
  });

  final int index;
  final Widget? lead;
  final String title;
  final String? detail;
  final String trailing;

  /// The row whose screen is open beside the list.
  final bool selected;
  final VoidCallback? onTap;

  @override
  Widget build(BuildContext context) {
    final String? sub = detail;
    final Widget? picture = lead;
    final Color mark = onTap == null ? FoxColors.faint : (selected ? FoxColors.text : FoxColors.muted);
    return InkWell(
      onTap: onTap,
      child: Container(
        color: selected ? FoxColors.surface : null,
        padding: EdgeInsets.symmetric(horizontal: FoxSpace.page, vertical: picture == null ? FoxSpace.rowV : 12),
        child: Row(
          crossAxisAlignment: CrossAxisAlignment.center,
          children: <Widget>[
            if (picture == null) SizedBox(width: 44, child: FoxLabel(index.toString().padLeft(2, '0'))),
            if (picture != null) picture,
            if (picture != null) const SizedBox(width: 18),
            Expanded(
              child: Column(
                crossAxisAlignment: CrossAxisAlignment.start,
                children: <Widget>[
                  Text(title, style: FoxText.row, maxLines: 2, overflow: TextOverflow.ellipsis),
                  if (sub != null) const SizedBox(height: 4),
                  if (sub != null) FoxLabel(sub),
                ],
              ),
            ),
            const SizedBox(width: 12),
            Text(trailing, style: FoxText.row.copyWith(color: mark)),
          ],
        ),
      ),
    );
  }
}

/// A choice of one out of a few words. The chosen one is bright, with a rule under it.
class FoxChoice<T> extends StatelessWidget {
  const FoxChoice({super.key, required this.options, required this.value, required this.onChanged});

  final Map<T, String> options;
  final T value;
  final ValueChanged<T> onChanged;

  @override
  Widget build(BuildContext context) {
    return Padding(
      padding: const EdgeInsets.symmetric(horizontal: FoxSpace.page - 4),
      child: Wrap(
        spacing: 12,
        children: <Widget>[
          for (final MapEntry<T, String> option in options.entries)
            Semantics(
              button: true,
              selected: option.key == value,
              child: InkWell(
                onTap: option.key == value ? null : () => onChanged(option.key),
                child: Container(
                  padding: const EdgeInsets.fromLTRB(4, 17, 4, 15),
                  decoration: BoxDecoration(
                    border: Border(
                      bottom: BorderSide(color: option.key == value ? FoxColors.text : Colors.transparent, width: 1),
                    ),
                  ),
                  child: FoxLabel(option.value, color: option.key == value ? FoxColors.text : FoxColors.muted),
                ),
              ),
            ),
        ],
      ),
    );
  }
}

/// A line with a handle, for a number from 0 to 100. The handle follows a drag from where it is, wherever the
/// finger lands, and a tap does not move it: a volume must not jump. [value] is null while it is not known.
class FoxSlider extends StatelessWidget {
  const FoxSlider({
    super.key,
    required this.label,
    required this.value,
    required this.onChanged,
    required this.onChangeEnd,
  });

  final String label;
  final int? value;
  final ValueChanged<int> onChanged;
  final VoidCallback onChangeEnd;

  @override
  Widget build(BuildContext context) {
    final int? now = value;
    return Semantics(
      label: label,
      child: SliderTheme(
        // The line starts and ends at the page margin: the clear area round the handle is as wide as that.
        data: const SliderThemeData(
          trackHeight: 2,
          trackShape: RectangularSliderTrackShape(),
          activeTrackColor: FoxColors.text,
          inactiveTrackColor: FoxColors.line,
          disabledActiveTrackColor: FoxColors.line,
          disabledInactiveTrackColor: FoxColors.line,
          thumbColor: FoxColors.text,
          disabledThumbColor: FoxColors.faint,
          thumbShape: RoundSliderThumbShape(enabledThumbRadius: 8, disabledThumbRadius: 8, elevation: 0, pressedElevation: 0),
          overlayColor: Colors.transparent,
          overlayShape: RoundSliderOverlayShape(overlayRadius: FoxSpace.page),
        ),
        child: Slider(
          value: (now ?? 0).clamp(0, 100).toDouble(),
          max: 100,
          allowedInteraction: SliderInteraction.slideOnly,
          semanticFormatterCallback: (double v) => '${v.round()}',
          onChanged: now == null
              ? null
              : (double v) {
                  if (v.round() != now) {
                    onChanged(v.round()); // a tap reports the value that is there already
                  }
                },
          onChangeEnd: (double v) => onChangeEnd(),
        ),
      ),
    );
  }
}

/// Rectangular button with an uppercase label. [filled] is the primary action.
class FoxButton extends StatelessWidget {
  const FoxButton({super.key, required this.label, required this.onPressed, this.filled = false});

  final String label;
  final VoidCallback? onPressed;
  final bool filled;

  @override
  Widget build(BuildContext context) {
    final bool enabled = onPressed != null;
    final Color edge = enabled ? FoxColors.text : FoxColors.faint;
    return Material(
      color: filled && enabled ? FoxColors.text : Colors.transparent,
      shape: RoundedRectangleBorder(side: BorderSide(color: edge, width: 1), borderRadius: BorderRadius.zero),
      child: InkWell(
        onTap: onPressed,
        child: Container(
          height: 48,
          alignment: Alignment.center,
          padding: const EdgeInsets.symmetric(horizontal: 18),
          child: FoxLabel(label, color: filled && enabled ? FoxColors.bg : edge),
        ),
      ),
    );
  }
}

/// A message strip for errors, shown above the footer.
class AlertStrip extends StatelessWidget {
  const AlertStrip({super.key, required this.message, this.onDismiss});

  final String message;
  final VoidCallback? onDismiss;

  @override
  Widget build(BuildContext context) {
    return InkWell(
      onTap: onDismiss,
      child: Container(
        width: double.infinity,
        padding: const EdgeInsets.symmetric(horizontal: FoxSpace.page, vertical: 12),
        decoration: const BoxDecoration(border: Border(top: BorderSide(color: FoxColors.alert, width: 1))),
        child: Text(message, style: FoxText.body.copyWith(color: FoxColors.alert)),
      ),
    );
  }
}

/// Section label: an uppercase legend sitting 10 above a full-width rule.
class SectionLabel extends StatelessWidget {
  const SectionLabel(this.text, {super.key, this.trailing});

  final String text;
  final String? trailing;

  @override
  Widget build(BuildContext context) {
    final String? end = trailing;
    return Column(
      crossAxisAlignment: CrossAxisAlignment.stretch,
      children: <Widget>[
        Padding(
          padding: const EdgeInsets.fromLTRB(FoxSpace.page, 0, FoxSpace.page, 10),
          child: Row(
            children: <Widget>[
              Expanded(child: FoxLabel(text)),
              if (end != null) FoxLabel(end),
            ],
          ),
        ),
        const Hairline(),
      ],
    );
  }
}

/// Text input with no box: mono at 20 over an underline that turns to the text colour
/// when focused.
class FoxField extends StatelessWidget {
  const FoxField({
    super.key,
    required this.controller,
    this.hint = '',
    this.obscure = false,
    this.maxLines = 1,
    this.small = false,
    this.action,
    this.onSubmitted,
    this.onChanged,
  });

  final TextEditingController controller;
  final String hint;
  final bool obscure;
  final int? maxLines;
  final bool small;

  /// The key at the lower right of the keyboard. Null: the usual one.
  final TextInputAction? action;
  final ValueChanged<String>? onSubmitted;
  final ValueChanged<String>? onChanged;

  @override
  Widget build(BuildContext context) {
    final TextStyle style = FoxText.mono.copyWith(fontSize: small ? 14 : 20);
    return TextField(
      controller: controller,
      obscureText: obscure,
      maxLines: obscure ? 1 : maxLines,
      autocorrect: false,
      enableSuggestions: false,
      style: style,
      cursorColor: FoxColors.text,
      cursorWidth: 1,
      textInputAction: action,
      onSubmitted: onSubmitted,
      onChanged: onChanged,
      decoration: InputDecoration(
        isDense: true,
        hintText: hint,
        hintStyle: style.copyWith(color: FoxColors.faint),
        contentPadding: const EdgeInsets.only(bottom: 12),
        enabledBorder: const UnderlineInputBorder(borderSide: BorderSide(color: FoxColors.line, width: 1)),
        focusedBorder: const UnderlineInputBorder(borderSide: BorderSide(color: FoxColors.text, width: 1)),
      ),
    );
  }
}

/// The one headline of a screen.
class Headline extends StatelessWidget {
  const Headline(this.text, {super.key});

  final String text;

  @override
  Widget build(BuildContext context) {
    return Padding(
      padding: const EdgeInsets.fromLTRB(FoxSpace.page, 40, FoxSpace.page, 36),
      child: Text(text, style: FoxText.display),
    );
  }
}

/// Body sentence inside the page margin.
class BodyText extends StatelessWidget {
  const BodyText(this.text, {super.key, this.color = FoxColors.muted});

  final String text;
  final Color color;

  @override
  Widget build(BuildContext context) {
    return Padding(
      padding: const EdgeInsets.fromLTRB(FoxSpace.page, 0, FoxSpace.page, 24),
      child: Text(text, style: FoxText.body.copyWith(color: color)),
    );
  }
}

/// A row of equal-width buttons, 12 apart, for the foot of a screen.
class ActionBar extends StatelessWidget {
  const ActionBar({super.key, required this.children});

  final List<Widget> children;

  @override
  Widget build(BuildContext context) {
    final List<Widget> row = <Widget>[];
    for (int i = 0; i < children.length; i++) {
      if (i > 0) {
        row.add(const SizedBox(width: 12));
      }
      row.add(Expanded(child: children[i]));
    }
    return Padding(
      padding: const EdgeInsets.symmetric(horizontal: FoxSpace.page, vertical: FoxSpace.rowV),
      child: Row(children: row),
    );
  }
}
