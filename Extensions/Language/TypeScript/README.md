# VeroScript for TypeScript

This Node.js 18.3+ SDK provides TypeScript source analysis, transpilation,
binding generation and a typed VeroScript host API. Install the matching native
JavaScript SDK alongside it to run scripts through the host API.

```sh
npm install ./veroscript-typescript-0.5.1.tgz ./veroscript-0.5.1-win-x64.tgz
```

Choose the JavaScript tarball that matches the operating system and architecture
of Node.js. The TypeScript tarball is shared across hosts and declares its
TypeScript 5.9.3 dependency. Use `NodeNext` module resolution for TypeScript
projects that target Node.js.

For AOT, extract the separate TypeScript tools archive for your host and supply
the generator's path. For example, on Windows run:

```powershell
npm exec -- vs-typescript aot .\main.vs --generator .\VeroScriptTypeScriptTools-0.5.1-win-x64\bin\VeroScriptTypeScriptAot.exe --output .\main.mts
```

For React Native mobile embedding (Android and iOS), use the shared `veroscript-react-native` package in [`VeroScriptJavaScriptMobile`](../JavaScript/VeroScriptJavaScriptMobile/README.md).
