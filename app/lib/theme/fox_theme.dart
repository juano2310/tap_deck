import 'package:flutter/material.dart';

/// Fox One visual language: monochrome, hairline rules, tight sans-serif headlines and
/// small uppercase monospace labels. Colour is reserved for status.
///
/// Taken from the Fox One app (lib/theme/fox_theme.dart). Two things differ: the fonts are
/// bundled (Inter, JetBrains Mono) so the web build and the printed cards match the phones,
/// and `ok` and `faint` follow the Fox One design system tokens.
class FoxColors {
  static const Color bg = Color(0xFF0A0A09);
  static const Color surface = Color(0xFF141413);
  static const Color line = Color(0xFF2A2A27);
  static const Color text = Color(0xFFF2F1EC);
  static const Color muted = Color(0xFF8E8D86);
  static const Color faint = Color(0xFF7D7C75);
  static const Color ok = Color(0xFF57A6FF);
  static const Color alert = Color(0xFFFF6A3D);
}

class FoxText {
  static const String sans = 'Inter';
  static const String monoFamily = 'JetBrainsMono';
  static const List<String> _monoFallback = <String>['Menlo', 'Roboto Mono', 'Courier'];

  /// Page headline.
  static const TextStyle display = TextStyle(
    color: FoxColors.text,
    fontFamily: sans,
    fontSize: 40,
    height: 1.02,
    fontWeight: FontWeight.w500,
    letterSpacing: -1.2,
  );

  /// Section or view title.
  static const TextStyle title = TextStyle(
    color: FoxColors.text,
    fontFamily: sans,
    fontSize: 26,
    height: 1.1,
    fontWeight: FontWeight.w500,
    letterSpacing: -0.6,
  );

  /// A row in a list.
  static const TextStyle row = TextStyle(
    color: FoxColors.text,
    fontFamily: sans,
    fontSize: 20,
    height: 1.2,
    fontWeight: FontWeight.w400,
    letterSpacing: -0.3,
  );

  static const TextStyle body = TextStyle(
    color: FoxColors.text,
    fontFamily: sans,
    fontSize: 15,
    height: 1.45,
    fontWeight: FontWeight.w400,
  );

  /// Small uppercase label. Callers pass text already in upper case.
  static const TextStyle label = TextStyle(
    color: FoxColors.muted,
    fontSize: 11,
    height: 1.3,
    fontWeight: FontWeight.w500,
    letterSpacing: 1.6,
    fontFamily: monoFamily,
    fontFamilyFallback: _monoFallback,
  );

  /// Monospace text for data: IDs, frequencies, file contents.
  static const TextStyle mono = TextStyle(
    color: FoxColors.text,
    fontSize: 14,
    height: 1.5,
    fontFamily: monoFamily,
    fontFamilyFallback: _monoFallback,
  );
}

class FoxSpace {
  static const double page = 24;
  static const double rowV = 18;

  /// The widest a column of text and rows gets (fox-measure).
  static const double measure = 720;

  /// From this width and height on, the card list stands beside the screen that is open.
  static const double wide = 720;
  static const double wideHeight = 480;
}

ThemeData buildFoxTheme() {
  final ThemeData base = ThemeData(brightness: Brightness.dark, useMaterial3: true, fontFamily: FoxText.sans);
  return base.copyWith(
    scaffoldBackgroundColor: FoxColors.bg,
    colorScheme: const ColorScheme.dark(
      primary: FoxColors.text,
      onPrimary: FoxColors.bg,
      secondary: FoxColors.text,
      onSecondary: FoxColors.bg,
      surface: FoxColors.bg,
      onSurface: FoxColors.text,
      error: FoxColors.alert,
      onError: FoxColors.bg,
    ),
    splashFactory: NoSplash.splashFactory,
    highlightColor: FoxColors.surface,
    dividerColor: FoxColors.line,
    textSelectionTheme: const TextSelectionThemeData(
      cursorColor: FoxColors.text,
      selectionColor: FoxColors.line,
      selectionHandleColor: FoxColors.text,
    ),
    progressIndicatorTheme: const ProgressIndicatorThemeData(
      color: FoxColors.text,
      linearTrackColor: FoxColors.line,
    ),
  );
}
