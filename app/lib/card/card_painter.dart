import 'dart:typed_data';
import 'dart:ui' as ui;

import 'package:flutter/material.dart';

import '../model/album.dart';
import '../theme/fox_theme.dart';
import 'card_layout.dart';

enum CardSide { front, back }

/// Everything needed to draw one card.
class CardArt {
  const CardArt({required this.album, this.cover, this.logo, this.ground = true});

  final Album album;

  /// The album cover, null while it loads or when there is none.
  final ui.Image? cover;

  /// The service's logo file, null when none is installed (its name is printed instead).
  final ui.Image? logo;

  /// False leaves the background clear, for printing on black cards.
  final bool ground;
}

TextPainter _layout(String text, TextStyle style, {double maxWidth = double.infinity, int maxLines = 1}) {
  final TextPainter tp = TextPainter(
    text: TextSpan(text: text, style: style),
    textDirection: TextDirection.ltr,
    maxLines: maxLines,
    ellipsis: '\u2026',
  );
  tp.layout(maxWidth: maxWidth);
  return tp;
}

/// Paints [tp] with its first baseline at [baseline]. With [right], x is the right edge.
void _draw(Canvas canvas, TextPainter tp, double x, double baseline, {bool right = false}) {
  final double ascent = tp.computeDistanceToActualBaseline(TextBaseline.alphabetic);
  tp.paint(canvas, Offset(right ? x - tp.width : x, baseline - ascent));
}

/// Draws one side of the card to fill [size]. The same code draws the preview and the
/// print files, so what is on screen is what is printed.
void paintCard(Canvas canvas, Size size, CardArt art, CardSide side) {
  final double k = size.width / CardLayout.width; // pixels per millimetre
  final Album album = art.album;
  final Paint fill = Paint();

  TextStyle sans(double mm, {FontWeight weight = FontWeight.w400, Color color = FoxColors.text, double tracking = 0}) {
    return TextStyle(
      fontFamily: FoxText.sans,
      fontSize: mm * k,
      fontWeight: weight,
      color: color,
      letterSpacing: tracking * k,
      height: 1.0,
    );
  }

  TextStyle mono(double mm, {Color color = FoxColors.muted, double tracking = CardLayout.labelTracking}) {
    return TextStyle(
      fontFamily: FoxText.monoFamily,
      fontSize: mm * k,
      fontWeight: FontWeight.w500,
      color: color,
      letterSpacing: tracking * k,
      height: 1.0,
    );
  }

  void rule(double y, {double x0 = 0, double x1 = CardLayout.width}) {
    fill.color = FoxColors.line;
    canvas.drawRect(Rect.fromLTRB(x0 * k, (y - CardLayout.rule / 2) * k, x1 * k, (y + CardLayout.rule / 2) * k), fill);
  }

  canvas.save();
  canvas.clipRect(Offset.zero & size);
  if (art.ground) {
    fill.color = FoxColors.bg;
    canvas.drawRect(Offset.zero & size, fill);
  }

  const double m = CardLayout.margin;
  const double textWidth = CardLayout.width - 2 * m;

  if (side == CardSide.front) {
    // Cover: a square across the full width, cropped from the centre.
    final Rect square = Rect.fromLTWH(0, 0, size.width, size.width);
    final ui.Image? cover = art.cover;
    if (cover != null) {
      final double w = cover.width.toDouble();
      final double h = cover.height.toDouble();
      final double s = w < h ? w : h;
      final Rect src = Rect.fromLTWH((w - s) / 2, (h - s) / 2, s, s);
      canvas.drawImageRect(cover, src, square, Paint()..filterQuality = FilterQuality.high);
    } else {
      fill.color = FoxColors.surface;
      canvas.drawRect(square, fill);
    }

    final TextPainter title = _layout(
      album.title.isEmpty ? 'Untitled' : album.title,
      sans(CardLayout.titleSize, weight: FontWeight.w500, tracking: -0.07)
          .copyWith(height: CardLayout.titleLine / CardLayout.titleSize),
      maxWidth: textWidth * k,
      maxLines: 2,
    );
    _draw(canvas, title, m * k, CardLayout.titleFirstBaseline * k);
    final int lines = title.computeLineMetrics().length;
    final double artistBaseline = CardLayout.titleFirstBaseline + CardLayout.titleLine * lines - 0.5;
    _draw(
      canvas,
      _layout(album.artist, sans(CardLayout.artistSize, color: FoxColors.muted), maxWidth: textWidth * k),
      m * k,
      artistBaseline * k,
    );

    rule(CardLayout.footRule);
    final ui.Image? logo = art.logo;
    if (logo != null) {
      final double lh = CardLayout.logoHeight * k;
      final double lw = lh * logo.width / logo.height;
      final Rect dst = Rect.fromLTWH(m * k, (CardLayout.footBaseline + 0.7) * k - lh, lw, lh);
      canvas.drawImageRect(
        logo,
        Rect.fromLTWH(0, 0, logo.width.toDouble(), logo.height.toDouble()),
        dst,
        Paint()..filterQuality = FilterQuality.high,
      );
    } else {
      _draw(
        canvas,
        _layout(album.service.label.toUpperCase(), mono(CardLayout.labelSize, color: FoxColors.text)),
        m * k,
        CardLayout.footBaseline * k,
      );
    }
    final int count = album.tracks.length;
    final int minutes = (album.totalSeconds / 60).round();
    final String facts = minutes > 0 ? '$count TRACKS  $minutes MIN' : (count > 0 ? '$count TRACKS' : '');
    _draw(
      canvas,
      _layout(facts, mono(CardLayout.labelSize)),
      (CardLayout.width - m + CardLayout.labelTracking) * k,
      CardLayout.footBaseline * k,
      right: true,
    );
  } else {
    final List<Track> tracks = album.tracks;
    _draw(canvas, _layout('TRACKS', mono(CardLayout.labelSize)), m * k, CardLayout.headBaseline * k);
    if (album.totalSeconds > 0) {
      _draw(
        canvas,
        _layout(formatDuration(album.totalSeconds), mono(CardLayout.labelSize)),
        (CardLayout.width - m + CardLayout.labelTracking) * k,
        CardLayout.headBaseline * k,
        right: true,
      );
    }
    rule(CardLayout.listTop);

    const double top = CardLayout.listTop;
    const double bottom = CardLayout.footRule;
    final int n = tracks.isEmpty ? 1 : tracks.length;
    final int cols = n <= CardLayout.twoColumnsAbove ? 1 : 2;
    final int rows = (n + cols - 1) ~/ cols;
    double pitch = (bottom - top) / rows;
    if (pitch > CardLayout.maxRowPitch) {
      pitch = CardLayout.maxRowPitch;
    }
    final double cap = cols == 1 ? 2.9 : 2.1;
    final double em = (pitch * 0.60).clamp(1.5, cap).toDouble();
    final double colWidth = (textWidth - (cols - 1) * CardLayout.columnGap) / cols;

    for (int i = 0; i < tracks.length; i++) {
      final int col = i ~/ rows;
      final int row = i % rows;
      final double x0 = m + col * (colWidth + CardLayout.columnGap);
      final double baseline = top + pitch * row + pitch * 0.5 + em * 0.36;
      _draw(
        canvas,
        _layout((i + 1).toString().padLeft(2, '0'), mono(em * 0.72, tracking: 0.15)),
        x0 * k,
        baseline * k,
      );
      double lengthWidth = 0;
      if (cols == 1 && tracks[i].seconds > 0) {
        final TextPainter length = _layout(formatDuration(tracks[i].seconds), mono(em * 0.72, tracking: 0));
        _draw(canvas, length, (x0 + colWidth) * k, baseline * k, right: true);
        lengthWidth = _layout('00:00', mono(em * 0.72, tracking: 0)).width / k + 1.2;
      }
      final double titleX = x0 + em * 2.1;
      _draw(
        canvas,
        _layout(tracks[i].title, sans(em), maxWidth: (colWidth - em * 2.1 - lengthWidth) * k),
        titleX * k,
        baseline * k,
      );
      if (pitch >= 3.3 && row < rows - 1) {
        if (cols > 1) {
          rule(top + pitch * (row + 1), x0: x0, x1: x0 + colWidth);
        } else {
          rule(top + pitch * (row + 1));
        }
      }
    }

    rule(CardLayout.footRule);
    final String legend = album.artist.isEmpty ? album.title : '${album.title} / ${album.artist}';
    _draw(
      canvas,
      _layout(legend.toUpperCase(), mono(CardLayout.labelSize), maxWidth: textWidth * k),
      m * k,
      CardLayout.footBaseline * k,
    );
  }
  canvas.restore();
}

class CardPainter extends CustomPainter {
  const CardPainter(this.art, this.side);

  final CardArt art;
  final CardSide side;

  @override
  void paint(Canvas canvas, Size size) => paintCard(canvas, size, art, side);

  @override
  bool shouldRepaint(CardPainter oldDelegate) => oldDelegate.art != art || oldDelegate.side != side;
}

/// One side of the card as a PNG at print size: 54 x 85.6 mm at [dpi] (1276 x 2022 px at 600).
Future<Uint8List> renderCardPng(CardArt art, CardSide side, {int dpi = CardLayout.dpi}) async {
  final int w = (CardLayout.width * dpi / 25.4).round();
  final int h = (CardLayout.height * dpi / 25.4).round();
  final ui.PictureRecorder recorder = ui.PictureRecorder();
  final Canvas canvas = Canvas(recorder, Rect.fromLTWH(0, 0, w.toDouble(), h.toDouble()));
  paintCard(canvas, Size(w.toDouble(), h.toDouble()), art, side);
  final ui.Image image = await recorder.endRecording().toImage(w, h);
  final ByteData? data = await image.toByteData(format: ui.ImageByteFormat.png);
  image.dispose();
  if (data == null) {
    throw StateError('The card could not be drawn.');
  }
  return data.buffer.asUint8List();
}

/// Decodes an image file (the cover, a logo) for drawing.
Future<ui.Image> decodeImage(Uint8List bytes) async {
  final ui.Codec codec = await ui.instantiateImageCodec(bytes);
  final ui.FrameInfo frame = await codec.getNextFrame();
  return frame.image;
}
