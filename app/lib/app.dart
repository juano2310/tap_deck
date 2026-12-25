import 'package:flutter/material.dart';

import 'app_controller.dart';
import 'screens/home_screen.dart';
import 'theme/fox_theme.dart';

class TapDeckApp extends StatefulWidget {
  const TapDeckApp({super.key, this.controller});

  /// Tests pass their own controller; the app creates and loads one otherwise.
  final AppController? controller;

  @override
  State<TapDeckApp> createState() => _TapDeckAppState();
}

class _TapDeckAppState extends State<TapDeckApp> {
  late final AppController _controller;
  late final bool _owns;

  @override
  void initState() {
    super.initState();
    final AppController? given = widget.controller;
    _owns = given == null;
    _controller = given ?? AppController();
    if (_owns) {
      _controller.load();
    }
  }

  @override
  void dispose() {
    if (_owns) {
      _controller.dispose();
    }
    super.dispose();
  }

  @override
  Widget build(BuildContext context) {
    return MaterialApp(
      title: 'Tap Deck',
      debugShowCheckedModeBanner: false,
      theme: buildFoxTheme(),
      home: HomeScreen(controller: _controller),
    );
  }
}
