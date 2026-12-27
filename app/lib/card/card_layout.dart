/// Card artwork measurements, in millimetres. assets/demo/card_reference.py in the project
/// draws the same layout from the same numbers; change them in both places.
class CardLayout {
  /// ISO ID-1 card, held upright.
  static const double width = 54.0;
  static const double height = 85.6;

  /// Left and right margin of all text.
  static const double margin = 4.0;

  /// Baseline of the bottom legend. It stays above the 2.7 mm the card rail covers.
  static const double footBaseline = height - 4.6;

  /// Hairline above the bottom legend.
  static const double footRule = height - 9.6;

  static const double rule = 0.12;

  // Front
  static const double titleSize = 4.6;
  static const double titleLine = 5.1;
  static const double titleFirstBaseline = width + 7.0;
  static const double artistSize = 3.0;
  static const double labelSize = 2.0;
  static const double labelTracking = 0.3;
  static const double logoHeight = 3.6;

  // Back
  static const double listTop = 8.6;
  static const double headBaseline = 6.4;
  static const double maxRowPitch = 4.7;
  static const int twoColumnsAbove = 24;
  static const double columnGap = 3.0;

  /// The most songs of an album that are printed as a list, in two columns. With more the type gets too
  /// small to read, and the back has a description and a few of the songs instead.
  static const int maxTracks = 40;

  // Back, with a description
  static const double aboutSize = 2.9;
  static const double aboutLine = 4.2;
  static const double aboutFirstBaseline = listTop + 5.4;
  static const int aboutLines = 8;

  /// From the last line of the description to "Includes songs like:", and on to the songs.
  static const double aboutGap = 7.4;
  static const int aboutSongs = 5;
  static const double songGap = 6.0;
  static const double songPitch = 5.0;
  static const double songArtistSize = 2.3;
  static const double songArtistLine = 3.3;
  static const double songPitchWithArtist = 7.6;

  // Back of a game
  static const double snapHeight = 36.0;

  /// Without a note there is room for a larger screenshot.
  static const double snapHeightAlone = 40.5;
  static const double factPitch = 4.7;
  static const double factSize = 2.7;
  static const double noteSize = 2.7;
  static const double noteLine = 3.8;

  /// Print resolution of the exported files.
  static const int dpi = 600;
}
