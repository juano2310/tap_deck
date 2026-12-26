import 'dart:async';
import 'dart:js_interop';
import 'dart:js_interop_unsafe';

import 'package:web/web.dart' as web;

@JS('JSON.stringify')
external JSString _stringify(JSAny? value);

int _serial = 0;

/// The public catalogues of Apple and Deezer do not let a web page read them across origins,
/// but they can answer as a script that calls a named function (JSONP). In a browser that is
/// the way in. Deezer has to be asked for it.
Future<String> fetchItunes(Uri uri) {
  final Completer<String> done = Completer<String>();
  final String name = '_tapdeck_${DateTime.now().millisecondsSinceEpoch}_${_serial++}';
  final web.HTMLScriptElement script = web.document.createElement('script') as web.HTMLScriptElement;

  void cleanUp() {
    globalContext.delete(name.toJS);
    script.remove();
  }

  globalContext.setProperty(
    name.toJS,
    ((JSAny? data) {
      if (!done.isCompleted) {
        done.complete(_stringify(data).toDart);
      }
      cleanUp();
    }).toJS,
  );
  script.onerror = ((web.Event event) {
    if (!done.isCompleted) {
      done.completeError(StateError('The lookup could not be loaded.'));
    }
    cleanUp();
  }).toJS;
  final Map<String, String> query = <String, String>{
    ...uri.queryParameters,
    if (uri.host == 'api.deezer.com') 'output': 'jsonp',
    'callback': name,
  };
  script.src = uri.replace(queryParameters: query).toString();
  web.document.head!.appendChild(script);

  return done.future.timeout(
    const Duration(seconds: 12),
    onTimeout: () {
      cleanUp();
      throw TimeoutException('The lookup timed out.');
    },
  );
}
