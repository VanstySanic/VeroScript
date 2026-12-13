# Installer lifecycle and safety

## Components and staging

`Core/` owns manifest validation, bundle archives, package metadata, path safety,
platform information, retries, and the install engine. `App/` owns the graphical
host and localized progress. `Tool/` owns bundle/build entry points. The core is
usable without the graphical app.

Installation stages each selected component, verifies copied files, writes an
installation record, and commits the transition. The record tracks product
identity, component roots, owned files, manifest fingerprint, and runtime PATH
mutation.

Before PATH or live component directories are changed, the engine writes an
atomic transaction journal beside every affected component root and holds an
exclusive per-parent-directory transaction lock.

`LoadRecordAsync` reads the installation record and transaction state without changing them. Select Recover installation in the wizard or run the installer Tool command `recover --record <path>` to explicitly recover a pending transaction. An exclusive lock protects every affected component parent. Windows PATH changes also share a per-user lock. Recovery rechecks the selected journal under the locks. Rollback removes a live destination only when its marker belongs to that transaction. Windows PATH rollback compares the raw text and registry type and requires a recorded write. Recovery preserves later edits and values whose write cannot be confirmed. The durable commit marker governs cleanup and is removed last.

Installation checks both the selected destination roots and, when supplied,
the root containing `ExistingInstallRecordPath` before loading the old record.
This also handles retrying an interrupted relocation with a different new
destination. Transaction states are `prepared`, `committed`, and `rolledback`;
terminal journals are cleanup markers and must not replay earlier PATH changes.

## Safety boundaries

Destination roots cannot overlap the protected payload or one another. Managed
destinations and ancestors are checked for links. Relative paths are resolved
under their intended root; traversal, absolute escapes, foreign entries, and
ambiguous ownership fail closed. Retried filesystem operations must not turn a
partial operation into success.

## Repair, relocation, and uninstall

The installer compares copied user files with the originals after moving the old tree and again before durable commit. A difference aborts the operation and recovery keeps the latest originals. Committed cleanup removes only files covered by the old install record. It keeps unmanaged originals in the sibling backup and reports its path, since an external program can still write through an open handle. The previous Installed Apps registration keeps its ownership marker until commit so rollback can restore its managed fields.

Repair requires the same product version, platform, architecture, and manifest
fingerprint recorded by the installation. Relocation validates existing and
sibling records, ownership, destination safety, and staged paths before moving.
Uninstall first stages all unowned files, then removes the owned PATH entry and
commits every component as one recoverable transaction. It removes only recorded
files and owned PATH entries and preserves unowned files. Failures before the
durable commit marker trigger rollback; a failed rollback retains its journal
and backups for a subsequent recovery attempt. After durable commit, backup or
journal cleanup failures do not report the successful installation as failed.

Do not manually delete transaction journals, stage directories, or backups while
an operation is active or awaiting recovery. Reopen the same product operation
using the original record/root. If recovery still fails, retain those files and
inspect the reported filesystem/PATH error before retrying.

## Unix shell-profile safety (`INSTALL-01`)

On Linux and macOS, shell-profile PATH updates enforce the following transaction contracts:

- **Canonical real-path locking**: Profile paths are canonicalized across symlinks (for example `/var` -> `/private/var` on macOS) before acquiring the per-profile lock and writing, preventing split locks or symlink escapes.
- **Persistent operation logs**: Profile mutation and recovery diagnostics are flushed to persistent installer logs rather than remaining only in transient console output.
- **External-edit preservation**: Updates re-read and merge external edits made outside the installer's managed block instead of overwriting user customizations.
- **Uninstall restoration across `$SHELL` changes**: Uninstall locates and restores the exact profile path recorded at install time rather than relying solely on the current `$SHELL`, removing only the installer-owned PATH block even if the user switched shells.

## Regression coverage

The test suite covers installation, update, relocation, optional-component
removal, repair and uninstall, including user-file preservation and PATH
ownership. Recovery cases include multi-parent journal reconciliation, stale
terminal journals, record loading before GUI operation startup, and relocation
retried through the old record root. Follow the
[release validation procedure](release-validation.md) to validate the candidate,
record its results, and distinguish engine tests from manual GUI testing.

<!-- docs-navigation -->

---

[Developer documentation](index.md) · [VeroScript](../../../../../Resources/Docs/Developer/en-US/index.md)

Language: [en-US](lifecycle-and-safety.md) · [de-DE](../de-DE/lifecycle-and-safety.md) · [es-ES](../es-ES/lifecycle-and-safety.md) · [fr-FR](../fr-FR/lifecycle-and-safety.md) · [it-IT](../it-IT/lifecycle-and-safety.md) · [ja-JP](../ja-JP/lifecycle-and-safety.md) · [ko-KR](../ko-KR/lifecycle-and-safety.md) · [pt-BR](../pt-BR/lifecycle-and-safety.md) · [ru-RU](../ru-RU/lifecycle-and-safety.md) · [zh-CN](../zh-CN/lifecycle-and-safety.md) · [zh-TW](../zh-TW/lifecycle-and-safety.md)
