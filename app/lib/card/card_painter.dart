import 'dart:typed_data';
import 'dart:ui' as ui;

import 'package:flutter/material.dart';

import '../model/album.dart';
import '../theme/fox_theme.dart';
import 'card_about.dart';
import 'card_layout.dart';

enum CardSide { front, back }

/// Everything needed to draw one card.
class CardArt {
  const CardArt({required this.album, this.cover, this.logo, this.snap});

  final Album album;

  /// The album cover, null while it loads or when there is none.
  final ui.Image? cover;

  /// The service's logo file, null when none is installed (its name is printed instead).
  final ui.Image? logo;

  /// A game's screenshot, for the back.
  final ui.Image? snap;
}

/// The inks of a card. On white they are the Fox One colours for a light band.
class CardInks {
  const CardInks._({required this.ground, required this.text, required this.muted, required this.line, required this.blank});

  /// Null leaves the ground clear.
  final Color? ground;
  final Color text;
  final Color muted;
  final Color line;

  /// Where the cover goes, while there is none.
  final Color blank;

  static const CardInks _black = CardInks._(
    ground: FoxColors.bg,
    text: FoxColors.text,
    muted: FoxColors.muted,
    line: FoxColors.line,
    blank: FoxColors.surface,
  );
  static const CardInks _clear = CardInks._(
    ground: null,
    text: FoxColors.text,
    muted: FoxColors.muted,
    line: FoxColors.line,
    blank: FoxColors.surface,
  );
  static const CardInks _white = CardInks._(
    ground: Color(0xFFFFFFFF),
    text: FoxColors.bg,
    muted: Color(0xFF56554F),
    line: Color(0xFFC4C3BC),
    blank: Color(0xFFE4E3DD),
  );

  static CardInks of(CardGround ground) => switch (ground) {
        CardGround.black => _black,
        CardGround.white => _white,
        CardGround.clear => _clear,
      };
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
  final CardInks ink = CardInks.of(album.ground);
  final Paint fill = Paint();

  TextStyle sans(double mm, {FontWeight weight = FontWeight.w400, Color? color, double tracking = 0}) {
    return TextStyle(
      fontFamily: FoxText.sans,
      fontSize: mm * k,
      fontWeight: weight,
      color: color ?? ink.text,
      letterSpacing: tracking * k,
      height: 1.0,
    );
  }

  TextStyle mono(double mm, {Color? color, double tracking = CardLayout.labelTracking}) {
    return TextStyle(
      fontFamily: FoxText.monoFamily,
      fontSize: mm * k,
      fontWeight: FontWeight.w500,
      color: color ?? ink.muted,
      letterSpacing: tracking * k,
      height: 1.0,
    );
  }

  void rule(double y, {double x0 = 0, double x1 = CardLayout.width}) {
    fill.color = ink.line;
    canvas.drawRect(Rect.fromLTRB(x0 * k, (y - CardLayout.rule / 2) * k, x1 * k, (y + CardLayout.rule / 2) * k), fill);
  }

  const double m = CardLayout.margin;
  const double textWidth = CardLayout.width - 2 * m;

  /// The top of the back: a label on the left, a figure on the right, a rule below.
  void head(String label, String figure) {
    _draw(canvas, _layout(label, mono(CardLayout.labelSize), maxWidth: (textWidth - 13) * k), m * k, CardLayout.headBaseline * k);
    if (figure.isNotEmpty) {
      _draw(
        canvas,
        _layout(figure, mono(CardLayout.labelSize)),
        (CardLayout.width - m + CardLayout.labelTracking) * k,
        CardLayout.headBaseline * k,
        right: true,
      );
    }
    rule(CardLayout.listTop);
  }

  /// The foot of the back: a rule, and what the card is.
  void foot() {
    rule(CardLayout.footRule);
    final String legend = album.artist.isEmpty || album.isGame ? album.title : '${album.title} / ${album.artist}';
    _draw(
      canvas,
      _layout(legend.toUpperCase(), mono(CardLayout.labelSize), maxWidth: textWidth * k),
      m * k,
      CardLayout.footBaseline * k,
    );
  }

  canvas.save();
  canvas.clipRect(Offset.zero & size);
  final Color? ground = ink.ground;
  if (ground != null) {
    fill.color = ground;
    canvas.drawRect(Offset.zero & size, fill);
  }

  if (side == CardSide.front) {
    // Cover: a square across the full width, cropped from the centre.
    final Rect square = Rect.fromLTWH(0, 0, size.width, size.width);
    final ui.Image? cover = art.cover;
    if (cover != null) {
      final double w = cover.width.toDouble();
      final double h = cover.height.toDouble();
      if (album.isGame) {
        // The picture of a game is seldom square and has its name at an edge: it is shown whole.
        fill.color = ink.blank;
        canvas.drawRect(square, fill);
        final double z = size.width / (w > h ? w : h);
        final Rect whole = Rect.fromCenter(center: square.center, width: w * z, height: h * z);
        canvas.drawImageRect(cover, Rect.fromLTWH(0, 0, w, h), whole, Paint()..filterQuality = FilterQuality.high);
      } else {
        final double s = w < h ? w : h;
        final Rect src = Rect.fromLTWH((w - s) / 2, (h - s) / 2, s, s);
        canvas.drawImageRect(cover, src, square, Paint()..filterQuality = FilterQuality.high);
      }
    } else {
      fill.color = ink.blank;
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
      _layout(album.artist, sans(CardLayout.artistSize, color: ink.muted), maxWidth: textWidth * k),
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
        _layout(album.source.toUpperCase(), mono(CardLayout.labelSize, color: ink.text)),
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
  } else if (album.isGame) {
    head(album.artist.toUpperCase(), album.facts['Year'] ?? '');
    double y = CardLayout.listTop;
    final ui.Image? snap = art.snap;
    if (snap != null) {
      final double high = album.about.isEmpty ? CardLayout.snapHeightAlone : CardLayout.snapHeight;
      fill.color = ink.blank;
      canvas.drawRect(Rect.fromLTWH(0, y * k, size.width, high * k), fill);
      final double w = snap.width.toDouble();
      final double h = snap.height.toDouble();
      final double z = (size.width / w) < (high * k / h) ? size.width / w : high * k / h;
      canvas.drawImageRect(
        snap,
        Rect.fromLTWH(0, 0, w, h),
        Rect.fromCenter(center: Offset(size.width / 2, (y + high / 2) * k), width: w * z, height: h * z),
        Paint()..filterQuality = FilterQuality.none, // its pixels stay sharp
      );
      y += high;
      rule(y);
    }
    for (final MapEntry<String, String> fact in album.facts.entries) {
      if (fact.key == 'Year' || y + CardLayout.factPitch > CardLayout.footRule) {
        continue;
      }
      final double baseline = (y + CardLayout.factPitch / 2 + 1.0) * k;
      final TextPainter name = _layout(fact.key.toUpperCase(), mono(CardLayout.labelSize));
      _draw(canvas, name, m * k, baseline);
      _draw(
        canvas,
        _layout(fact.value, sans(CardLayout.factSize), maxWidth: (textWidth - 3) * k - name.width),
        (CardLayout.width - m) * k,
        baseline,
        right: true,
      );
      y += CardLayout.factPitch;
      rule(y);
    }
    final bool bare = snap == null && album.facts.length < 2;
    final String note = album.about.isEmpty && bare ? describe(album) : album.about;
    final int lines = (CardLayout.footRule - 1.4 - y) ~/ CardLayout.noteLine;
    if (note.isNotEmpty && lines > 0) {
      _draw(
        canvas,
        _layout(
          note,
          sans(CardLayout.noteSize).copyWith(height: CardLayout.noteLine / CardLayout.noteSize),
          maxWidth: textWidth * k,
          maxLines: lines,
        ),
        m * k,
        (y + CardLayout.noteLine) * k,
      );
    }
    foot();
  } else if (isDescribed(album)) {
    final int count = album.tracks.length;
    head('ABOUT', count > 0 ? '$count TRACKS' : '');
    final TextPainter about = _layout(
      describe(album),
      sans(CardLayout.aboutSize).copyWith(height: CardLayout.aboutLine / CardLayout.aboutSize),
      maxWidth: textWidth * k,
      maxLines: CardLayout.aboutLines,
    );
    double y = CardLayout.aboutFirstBaseline;
    _draw(canvas, about, m * k, y * k);
    y += CardLayout.aboutLine * (about.computeLineMetrics().length - 1);

    final List<Track> songs = highlights(album, CardLayout.aboutSongs);
    if (songs.isNotEmpty) {
      // The artist is named where it is not the one on the front.
      final bool named = songs.any((Track t) => t.artist.isNotEmpty && t.artist != album.artist);
      y += CardLayout.aboutGap;
      _draw(
        canvas,
        _layout(
          songs.length == count ? 'Songs:' : 'Includes songs like:',
          sans(CardLayout.aboutSize, color: ink.muted),
        ),
        m * k,
        y * k,
      );
      y += CardLayout.songGap;
      for (final Track song in songs) {
        // A long description leaves room for fewer songs.
        if (y + (named ? CardLayout.songArtistLine : 0) > CardLayout.footRule - 2.4) {
          break;
        }
        _draw(canvas, _layout(song.title, sans(CardLayout.aboutSize), maxWidth: textWidth * k), m * k, y * k);
        if (named) {
          _draw(
            canvas,
            _layout(song.artist, sans(CardLayout.songArtistSize, color: ink.muted), maxWidth: textWidth * k),
            m * k,
            (y + CardLayout.songArtistLine) * k,
          );
        }
        y += named ? CardLayout.songPitchWithArtist : CardLayout.songPitch;
      }
    }
    foot();
  } else {
    final List<Track> tracks = album.tracks;
    head('TRACKS', album.totalSeconds > 0 ? formatDuration(album.totalSeconds) : '');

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

    foot();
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
