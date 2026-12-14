# 版本与契约规范

本页集中登记 VeroScript 维护的六层版本与兼容性契约、当前 0.8.1 生效值、唯一权威定义位置及升级触发条件。自动化一致性校验位于 `Resources/Tools/Packaging/tests/test_veroscript_version_contracts.py`。

## 六层契约总表

| 层级 | 契约标识 | 当前 0.8.1 生效值 | 定义位置 | 升级触发条件 |
| --- | --- | --- | --- | --- |
| 1. 产品版本 | `VEROSCRIPT_VERSION`、`nativeVersion`、48 项已登记业务及模块/GUI/SDK/编辑器清单 | `0.8.1`（`{0, 8, 1}`，含 `Java`、`Media`、`CEF`、`WebView`、`GuiMedia`/`GuiCEF`/`GuiWebView` 共 48 项业务） | `VeroScript/Public/VeroScriptVersion.h`、`Resources/Tools/Packaging/ReleaseVersions.json`、`Modules/Multimedia/VeroScriptGui/Public/VeroScriptGuiVersion.h` | 任何面向用户的主/次/修订版本发布。产品版本号本身不得单独替代二进制格式或 ABI 校验。 |
| 2. 字节码魔数与独立版本 | `VEROSCRIPT_BC_MAGIC`、`VEROSCRIPT_BC_VERSION`、`VEROSCRIPT_BYTECODE_LAYOUT` | 魔数：永久固定 `"VSBC"`（`0x43425356`）；版本：`0.7.1`（`{0, 7, 1}`）（0.8.1 沿用不变）；布局：`0x71C4B8E29A530F61ull` | `VeroScript/Public/VeroScriptBytecode.h`、`VeroScript/Public/VeroScriptVersion.h`、`VeroScript/Public/VeroScriptBytecodeIO.h` | `VEROSCRIPT_BC_MAGIC` 永久固定为 `"VSBC"`，禁止更改魔数。仅在指令集、序列化结构或已编译语义不变量变更时递增 `VEROSCRIPT_BC_VERSION`；二进制布局变更时更新 `VEROSCRIPT_BYTECODE_LAYOUT`。旧 `.vsbc` 缓存自动失效并重建。 |
| 3. 二进制包映像（`VSPK`） | `VEROSCRIPT_PACKAGE_MAGIC`、`VEROSCRIPT_PACKAGE_FORMAT_MAJOR`、`VEROSCRIPT_PACKAGE_FORMAT_MINOR` | 魔数：永久固定 `"VSPK"`（`0x4B505356`）；格式：`1.1` | `VeroScript/Public/VeroScriptPackage.h` | `VSPK` 魔数永久固定，仅约束 `.vslib` 与已编译 `.vsapp` 内嵌 `program/entry.bin` 映像（区别于第 6 层外层 `.vsapp` ZIP 描述及第 2 层 `.vsbc` 启动缓存）。不兼容映像在加载前直接拒绝，须从源码重建。 |
| 4. C Interop ABI | `VS_INTEROP_ABI_VERSION`、`veroscript/interop-identity.json`（`REL-05`） | `0x00000102`（ABI `0.1.2`）；Python wheel 身份文件 `veroscript/interop-identity.json` | `VeroScriptInterop/Public/VeroScriptInterop.h`（与 `VeroScriptInterop/Private/VeroScriptInterop.def` 及 `VeroScriptInterop/Private/Tests/VeroScriptInteropCHeaderTest.c` 保持三向一致） | 仅在导出 C ABI 符号、调用约定、结构体字段布局或枚举语义变化时递增。0.8.1 维持 `0x00000102` 不变；各语言分发包通过 `verify_bound_interop` 核对同批 Core/Interop 绑定，Python wheel 另随包附带 `veroscript/interop-identity.json`（`REL-05`）约束内嵌原生 Interop 身份。 |
| 5. Core 自动哈希契约 | `VEROSCRIPT_JIT_PUBLIC_ABI`、`VEROSCRIPT_CORE_IMPLEMENTATION_ID`、`VEROSCRIPT_NATIVE_EXTENSION_CONTRACT` | 构建期自动生成的 SHA-256 哈希 | `VeroScript/CMakeLists.txt` -> `Generated/VeroScriptJitBuild.h` | 全自动计算，严禁手动编辑。当参与哈希的 `VeroScript/Public/*.h`、`VeroScript/Private/*` 或 `Shared/Private/*` 变更时自动更新，保证 Core、VM、AsmJit 与原生扩展同构匹配。 |
| 6. 外层 `.vsapp` ZIP 描述、Runtime、构建与包锁清单 | `veroscript-app.json`、`veroscript-app.files.json`、`veroscript-runtime.json`、`veroscript-build.json`、`veroscript-lock.json`、`PackageManagerCapabilityVersion`、`CompileInputProofVersion`、Build `cacheRevision`、内存复用键、C++ `.vsbc` 缓存键与证明边车 | App/AppFiles/Runtime/Build：`formatVersion = "0.1.1"`；Package/Lock/InstallState/Deployment：`"0.2.1"`；Project/Component/Registry：`"0.1.1"`；能力版本：`"0.8.1"`；`CompileInputProofVersion = 3`；Build `cacheRevision = 7`；内存键：`vs-prep-v2`、`vs-pqs-v3`、`proof:v3`；C++ 文件缓存键：`"vs-env-vsbc-v2"`，证明边车：`"vs-env-proof-v1"`（`ver=3`） | `VeroScriptApplication/Resources/Schemas/*.schema.json`、`VeroScriptBuild/Resources/Schemas/veroscript-build.schema.json`、`VeroScriptPackageManager/Public/VeroScriptPackageContracts.h`、`VeroScriptPackageManager/Resources/Schemas/*.schema.json`、`VeroScript/Public/VeroScriptCompileInputs.h`、`VeroScriptBuild/Private/VeroScriptBuild.cpp`、`Extensions/Language/Cpp/VeroScriptCpp/Private/VeroScriptEngineInternal.cpp` | 外层 `.vsapp` ZIP 容器负责描述 Schema、`requirements.coreVersion` 目标 Core 精确校验及外置锁身份绑定（`source` 入口由目标 Core 编译，`compiled-image` 入口同时校验第 3 层 `VSPK`）。当 Schema、锁文件或缓存/证明规则出现不兼容变更时递增对应版本或标识（`vs-env-vsbc-v2`、`vs-env-proof-v1`、`CompileInputProofVersion`、`cacheRevision`）。 |

## 磁盘增量缓存契约（`CORE-11`，`VSIC v3`）

`CORE-11` 与 `INC-01..06` 维护独立于 `.vsbc` 启动缓存、`.vslib`/`.vsapp`（`VSPK`）映像与外层 `.vsapp` ZIP 容器的本地磁盘增量编译缓存：

- **分片命名与头契约**：按模块落盘为 `mod_<sha256_24>.vsic`，包含 `Magic = "VSIC"`、`FormatVersion = 3`、构建期 `VEROSCRIPT_CORE_IMPLEMENTATION_ID` 契约串、SHA-256 负载摘要及无裸指针的 `FRelocatableFunctionRecord`（携带 `ProofFormatVersion`、`ProgramSurfaceDigest`、`ParameterScopeDigest`、完整局部静态常量元数据与传递编译期依赖证明）。旧版 `VSIC v1` 与 `VSIC v2` 分片会自动失效并平滑升级。
- **落盘、淘汰与会话预算**：写入采用临时文件原子重命名；目录容量受 `FCompileOptions::IncrementalCacheMaxBytes`（默认 `64 MiB`）约束，按修改时间（mtime）有界淘汰；`FCompileReuseSession` 还支持通过 `FCompileReuseSessionOptions`（PIMPL 构造函数重载）配置内存复用预算。
- **静默降级为内存编译**：遇契约/版本不匹配、分片损坏、`Cacheable = false` 编译处理器、编译期产生警告或目录只读/不可写时，自动失效或静默降级为内存编译，不影响正常构建结果。
- **与已冻结格式/ABI 的边界**：`VSIC v3` 仅作用于本地编译缓存，**不改变**已冻结的 `VSBC` 字节码格式、`.vsapp`/`.vslib`（`VSPK`）包结构或 C Interop ABI `0x102`。

## 动态 GUI 扩展桥接 ABI（`GUI-28`）

动态加载的 `vs-gui-*` 扩展包（`VeroScriptGuiMedia`、`VeroScriptGuiCEF`、`VeroScriptGuiWebView`）通过 `Modules/Multimedia/VeroScriptGui/Public/VeroScriptGuiExtensionBridge.h` 定义的窄桥接与 `VeroScriptGui` 绑定：

- **查询入口与版本**：扩展导出 `veroscript_gui_extension_query`（`GuiExtensionQuerySymbol`），并在 `FGuiExtensionHostBridge` 与 `FGuiExtensionDescriptor` 两侧校验 `GuiExtensionBridgeAbiVersion = 1`。
- **二进制兼容指纹**：`FGuiExtensionDescriptor` 携带 `PointerSize`（`sizeof(void*)`）以及由 `GetGuiExtensionAbiFingerprint()` 生成的 `BuildAbiFingerprint`（编译器、CRT/标准库与指针宽度），在初始化前即拒绝不匹配的动态扩展二进制。

## 校验规则

1. `VEROSCRIPT_BC_MAGIC` 永久固定为 `"VSBC"`（`0x43425356`），禁止引入替代魔数。
2. 凡涉及字节码或包格式的不兼容语义边界，必须通过新旧读端双向拒载实测，以及旧 `.vsbc` 启动缓存自动失效重建回归。
3. 修改上述任一契约文件后，须运行 `python -m unittest discover -s Resources/Tools/Packaging/tests -p "test_veroscript_version_contracts.py"` 核验一致性。

<!-- docs-navigation -->

---

[开发文档](index.md)

语言: [en-US](../en-US/version-contracts.md) · [de-DE](../de-DE/version-contracts.md) · [es-ES](../es-ES/version-contracts.md) · [fr-FR](../fr-FR/version-contracts.md) · [it-IT](../it-IT/version-contracts.md) · [ja-JP](../ja-JP/version-contracts.md) · [ko-KR](../ko-KR/version-contracts.md) · [pt-BR](../pt-BR/version-contracts.md) · [ru-RU](../ru-RU/version-contracts.md) · [zh-CN](version-contracts.md) · [zh-TW](../zh-TW/version-contracts.md)
