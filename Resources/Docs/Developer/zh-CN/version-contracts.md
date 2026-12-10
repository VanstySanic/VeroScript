# 版本与契约规范

本页集中登记 VeroScript 维护的六层版本与兼容性契约、当前 0.5.1 生效值、唯一权威定义位置及升级触发条件。自动化一致性校验位于 `Resources/Tools/Packaging/tests/test_veroscript_version_contracts.py`。

## 六层契约总表

| 层级 | 契约标识 | 当前 0.5.1 生效值 | 定义位置 | 升级触发条件 |
| --- | --- | --- | --- | --- |
| 1. 产品版本 | `VEROSCRIPT_VERSION`、`nativeVersion`、40 项已登记业务及模块/GUI/SDK/编辑器清单 | `0.5.1`（`{0, 5, 1}`，含 `Java` 共 40 项业务） | `VeroScript/Public/VeroScriptVersion.h`、`Resources/Tools/Packaging/ReleaseVersions.json`、`Modules/Multimedia/VeroScriptGui/Public/VeroScriptGuiVersion.h` | 任何面向用户的主/次/修订版本发布。产品版本号本身不得单独替代二进制格式或 ABI 校验。 |
| 2. 字节码魔数与独立版本 | `VEROSCRIPT_BC_MAGIC`、`VEROSCRIPT_BC_VERSION`、`VEROSCRIPT_BYTECODE_LAYOUT` | 魔数：永久固定 `"VSBC"`（`0x43425356`）；版本：`0.5.1`（`{0, 5, 1}`）；布局：`0xD5F91E6A8B704C32ull` | `VeroScript/Public/VeroScriptBytecode.h`、`VeroScript/Public/VeroScriptVersion.h`、`VeroScript/Public/VeroScriptBytecodeIO.h` | `VEROSCRIPT_BC_MAGIC` 永久固定为 `"VSBC"`，禁止更改魔数。仅在指令集、序列化结构或已编译语义不变量变更时递增 `VEROSCRIPT_BC_VERSION`；二进制布局变更时更新 `VEROSCRIPT_BYTECODE_LAYOUT`。旧 `.vsbc` 缓存自动失效并重建。 |
| 3. 二进制包格式版本 | `VEROSCRIPT_PACKAGE_MAGIC`、`VEROSCRIPT_PACKAGE_FORMAT_MAJOR`、`VEROSCRIPT_PACKAGE_FORMAT_MINOR` | 魔数：永久固定 `"VSPK"`（`0x4B505356`）；格式：`1.1` | `VeroScript/Public/VeroScriptPackage.h` | `VSPK` 魔数永久固定。`.vslib` 或 `.vsapp` 容器帧结构、嵌入元数据或语义边界变更时递增次/主版本（0.5.1 由 `1.0` 升至 `1.1`，覆盖泛型别名开放记录、双层 `const` 接口与形参元数据）。不兼容包在加载前直接拒绝。 |
| 4. C Interop ABI | `VS_INTEROP_ABI_VERSION` | `0x00000102`（ABI `0.1.2`） | `VeroScriptInterop/Public/VeroScriptInterop.h`（与 `VeroScriptInterop/Private/VeroScriptInterop.def` 及 `VeroScriptInterop/Private/Tests/VeroScriptInteropCHeaderTest.c` 保持三向一致） | 仅在导出 C ABI 符号、调用约定、结构体字段布局或枚举语义变化时递增。0.5.1 维持 `0x00000102` 不变；各语言分发包另通过 `verify_bound_interop` 核对同批 Core/Interop 绑定。 |
| 5. Core 自动哈希契约 | `VEROSCRIPT_JIT_PUBLIC_ABI`、`VEROSCRIPT_CORE_IMPLEMENTATION_ID`、`VEROSCRIPT_NATIVE_EXTENSION_CONTRACT` | 构建期自动生成的 SHA-256 哈希 | `VeroScript/CMakeLists.txt` -> `Generated/VeroScriptJitBuild.h` | 全自动计算，严禁手动编辑。当参与哈希的 `VeroScript/Public/*.h`、`VeroScript/Private/*` 或 `Shared/Private/*` 变更时自动更新，保证 Core、VM、AsmJit 与原生扩展同构匹配。 |
| 6. 应用、Runtime、构建与包锁清单 | `veroscript-app.json`、`veroscript-app.files.json`、`veroscript-runtime.json`、`veroscript-build.json`、`veroscript-lock.json`、`PackageManagerCapabilityVersion`、`.vsbc.proof` | App/AppFiles/Runtime/Build：`formatVersion = "0.1.1"`；Package/Lock/InstallState/Deployment：`"0.2.1"`；Project/Component/Registry：`"0.1.1"`；能力版本：`"0.5.1"`；缓存证明：`"vs-env-proof-v1"` | `VeroScriptApplication/Resources/Schemas/*.schema.json`、`VeroScriptBuild/Resources/Schemas/veroscript-build.schema.json`、`VeroScriptPackageManager/Public/VeroScriptPackageContracts.h`、`VeroScriptPackageManager/Resources/Schemas/*.schema.json`、`Extensions/Language/Cpp/VeroScriptCpp/Private/VeroScriptEngineInternal.cpp` | 当 Schema、锁文件或安装/缓存证明出现不兼容变更时递增对应 `formatVersion` 或证明标识；向后兼容的可选增量字段（如 `environment.provision = "locked"` 与 `extensions.lockedProvisioning`）保持当前格式版本并显式声明能力。 |

## 校验规则

1. `VEROSCRIPT_BC_MAGIC` 永久固定为 `"VSBC"`（`0x43425356`），禁止引入替代魔数。
2. 凡涉及字节码或包格式的不兼容语义边界，必须通过新旧读端双向拒载实测，以及旧 `.vsbc` 启动缓存自动失效重建回归。
3. 修改上述任一契约文件后，须运行 `python -m unittest discover -s Resources/Tools/Packaging/tests -p "test_veroscript_version_contracts.py"` 核验一致性。

<!-- docs-navigation -->

---

[开发文档](index.md)

语言: [en-US](../en-US/version-contracts.md) · [fr-FR](../fr-FR/version-contracts.md) · [ja-JP](../ja-JP/version-contracts.md) · [ko-KR](../ko-KR/version-contracts.md) · [zh-CN](version-contracts.md) · [zh-TW](../zh-TW/version-contracts.md)
