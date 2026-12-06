# VeroScript for JavaScript

Use VeroScript from Node.js 18 or later through the native Node-API 8 addon.
Choose the tarball for the operating system and architecture of your Node.js
process. The SDK includes its matching VeroScript Interop library, standard
library, localization and JavaScript AOT compiler.

```sh
npm install ./veroscript-0.3.1-win-x64.tgz
```

```js
import { Session } from 'veroscript';

const session = new Session();
try {
	const loaded = session.loadSource('int main() { return 42; }');
	if (!loaded.success) throw new Error(JSON.stringify(loaded.diagnostics));
	const result = session.run();
	if (!result.success) throw new Error(JSON.stringify(result.diagnostics));
	console.log(result.exitCode);
} finally {
	session.close();
}
```

Use `veroscript-js` or `veroscript/tools` for source analysis, transpilation,
binding generation and AOT. Install TypeScript 5.9.x alongside the SDK for the
source parser used by analysis, transpilation and binding generation.
