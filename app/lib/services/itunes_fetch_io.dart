import 'package:http/http.dart' as http;

/// Phones and desktops read the public catalogues of Apple and Deezer directly.
Future<String> fetchItunes(Uri uri) async {
  final http.Response response = await http.get(uri).timeout(const Duration(seconds: 12));
  if (response.statusCode != 200) {
    throw StateError('The lookup answered ${response.statusCode}.');
  }
  return response.body;
}
