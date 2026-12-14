// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

using VeroScriptInstaller.Core;
using VeroScriptInstaller.Core.Platform;
using System.IO.Compression;
using System.Security.Cryptography;
using Microsoft.Win32;
using System.Text.Json.Nodes;

namespace VeroScriptInstaller.Tests;
internal static partial class Program
{
	private static readonly string[] StandardLibraryModules = ["algorithm.vs", "attribute.vs", "bigint.vs", "callable.vs", "compiler.vs", "concurrent.vs", "core.vs", "delegate.vs", "i18n.vs", "io.vs", "math.vs", "memory.vs", "numeric.vs", "path.vs", "random.vs", "rational.vs", "string.vs", "traits.vs"];
	public static async Task<int> Main()
	{
		var tests = new (string Name, Func<Task> Run)[]
		{
			("association-registry-identities-are-case-insensitive", AssociationRegistryCaseInsensitiveAsync),
			("associations-explicit-opt-in-and-quoted-handlers", AssociationsOptInAsync),
			("associations-update-removes-only-disabled-owned-values", AssociationsOptOutAsync),
			("associations-preserve-competing-app-and-package-icon", AssociationsCompetingAppAsync),
			("associations-repair-preserves-user-edits-and-tombstones", AssociationsRepairAsync),
			("associations-independent-installations-and-new-owner", AssociationsSideBySideAsync),
			("associations-relocation-is-reversible", AssociationsRelocationAsync),
			("associations-partial-write-and-uninstall-failures-roll-back", AssociationsFailureAsync),
			("associations-cancellation-preserves-concurrent-user-edit", AssociationsCancellationAsync),
			("associations-crash-recovery-and-committed-finalization", AssociationsRecoveryAsync),
			("associations-records-reject-forged-ownership", AssociationsInvalidRecordAsync),
			("associations-historical-records-never-infer-ownership", AssociationsLegacyAsync),
			("associations-missing-resources-and-unsupported-platform", AssociationsUnsupportedAsync),
			("windows-registry-adapter-uses-isolated-test-root", AssociationRegistryAdapterAsync),
			("modules-do-not-provide-installers", ModulesDoNotProvideInstallersAsync),
			("foreign-bundles-can-be-built-and-audited-but-not-installed", CrossTargetBundleAsync),
			("functional-installer-omits-docs-and-examples", FunctionalInstallerOmitsAuxiliaryContentAsync),
			("exception-assertions-reject-no-throw", ExceptionAssertionsRejectNoThrowAsync),
			("linux-install-root-honors-absolute-xdg", LinuxInstallRootHonorsXdgAsync),
			("unix-python-requires-native-interop", UnixPythonRequiresNativeInteropAsync),
			("install-two-components-without-path", InstallTwoComponentsWithoutPathAsync),
			("path-is-explicit-opt-in-and-uninstalled", PathIsExplicitOptInAsync),
			("owned-path-can-be-removed-during-update", OwnedPathCanBeRemovedDuringUpdateAsync),
			("runtime-relocation-moves-owned-path", RuntimeRelocationMovesOwnedPathAsync),
			("runtime-relocation-rolls-back-path-on-failure", RuntimeRelocationRollsBackPathAsync),
			("failed-uninstall-restores-files-and-path", FailedUninstallRestoresFilesAndPathAsync),
			("maintenance-refuses-late-user-file-changes", MaintenanceRejectsLateUserFilesAsync),
			("committed-cleanup-retains-unmanaged-originals", CleanupRetainsUnmanagedOriginalsAsync),
			("committed-recovery-reports-unmanaged-originals", RecoverReportsUnmanagedOriginalsAsync),
			("interrupted-transactions-recover-or-finalize", InterruptedTransactionsRecoverOrFinalizeAsync),
			("registered-uninstall-is-owned-and-reversible", InstalledApplicationsTransactionAsync),
			("interrupted-uninstall-restores-installed-apps-entry", InstalledApplicationRemovalRollsBackAsync),
			("installation-discovery-is-read-only", InstallationProbeIsReadOnlyAsync),
			("maintenance-requires-explicit-recovery-and-current-identity", MaintenanceRequiresExplicitRecoveryAsync),
			("transaction-rejects-unowned-stage-before-copy-or-recovery", TransactionRejectsUnownedStageAsync),
			("cancelled-install-cleans-owned-unsealed-stage", CancelledInstallCleansOwnedStageAsync),
			("transaction-rollback-preserves-unowned-destinations", TransactionRollbackPreservesUnownedDestinationsAsync),
			("transaction-rollback-preserves-edits-to-published-stage", RollbackPreservesPublishedEditsAsync),
			("legacy-recovery-retains-all-stages-when-one-component-is-ambiguous", LegacyRecoveryRetainsAllStagesAsync),
			("installer-rejects-old-or-missing-record-and-journal-formats-before-maintenance", UnsupportedInstallerDataAsync),
			("a-routable-legacy-journal-does-not-block-a-versioned-sibling", LegacyJournalAllowsDisjointSiblingAsync),
			("windows-path-transaction-preserves-raw-value-and-kind", WindowsPathTransactionPreservesRawValueAsync),
			("relocation-recovers-from-old-record-root", RelocationRecoversFromOldRecordRootAsync),
			("relocation-rejects-another-components-directory", RelocationRejectsAnotherComponentsDirectoryAsync),
			("repair-restores-files-and-path-ownership", RepairRestoresFilesAndPathOwnershipAsync),
			("failed-repair-preserves-installed-generation", FailedRepairPreservesInstallationAsync),
			("tampered-payload-is-rejected", TamperedPayloadIsRejectedAsync),
			("unmanaged-destination-is-preserved", UnmanagedDestinationIsPreservedAsync),
			("destination-cannot-overlap-installer", DestinationCannotOverlapInstallerAsync),
			("tampered-path-ownership-is-rejected", TamperedPathOwnershipIsRejectedAsync),
			("unsafe-manifest-path-is-rejected", UnsafeManifestPathIsRejectedAsync),
			("missing-manifest-product-version-is-rejected", MissingManifestProductVersionIsRejectedAsync),
			("runtime-requires-region-tagged-localization", RegionTaggedLocalizationRequiredAsync),
			("runtime-requires-complete-standard-library", CompleteStandardLibraryRequiredAsync),
			("runtime-requires-explicit-vm", RuntimeVmRequiredAsync),
			("bundle-roots-cannot-overlap", BundleRootsCannotOverlapAsync),
			("bundle-excludes-local-workspace-settings", BundleExcludesLocalWorkspaceSettingsAsync),
			("downgrade-requires-explicit-opt-in", DowngradeRequiresOptInAsync),
			("repair-requires-exact-package", RepairRequiresExactPackageAsync),
			("multi-component-updates-are-atomic", MultiComponentUpdatesAreAtomicAsync),
			("null-manifest-collections-are-rejected", NullManifestCollectionsAreRejectedAsync),
			("upgrade-preserves-existing-path-ownership", UpgradePreservesPathOwnershipAsync),
			("upgrade-preserves-user-owned-files", UpgradePreservesUserOwnedFilesAsync),
			("same-version-update-restores-executable-permissions", SameVersionUpdateRestoresExecutablePermissionsAsync),
			("upgrade-rejects-new-payload-user-file-conflicts", UpgradeRejectsUserFileConflictAsync),
			("windows-commit-retries-transient-locks", WindowsCommitRetriesTransientLocksAsync),
			("unix-path-block-supports-multiple-installs", UnixPathBlockSupportsMultipleInstallsAsync),
			("unix-profile-serializes-across-different-install-roots", UnixProfileSerializesAcrossDifferentInstallRootsAsync),
			("unix-profile-external-edit-merge-and-corrupt-block-reject", UnixProfileExternalEditMergeAndCorruptBlockRejectAsync),
			("unix-profile-shell-change-uninstall-and-crash-recovery", UnixProfileShellChangeUninstallAndCrashRecoveryAsync),
			("windows-path-edit-preserves-existing-text", WindowsPathEditPreservesExistingTextAsync),
			("embedded-bundle-round-trips-and-verifies", EmbeddedBundleRoundTripsAsync),
			("single-file-content-is-bound-to-installer", SingleFileContentIsBoundAsync),
			("external-content-is-bound-to-installer", ExternalContentIsBoundAsync),
			("single-file-content-seeks-across-parts", SingleFileContentSeeksAcrossPartsAsync),
			("single-file-content-rejects-links", SingleFileContentRejectsLinksAsync),
			("embedded-bundle-rejects-path-traversal", EmbeddedBundleRejectsPathTraversalAsync),
			("embedded-bundle-rejects-linked-destination", EmbeddedBundleRejectsLinkedDestinationAsync),
			("sdk-product-installs-independent-components", SdkProductInstallsIndependentComponentsAsync),
			("sdk-product-installs-docs-component", SdkProductInstallsDocsComponentAsync),
			("different-products-cannot-replace-each-other", DifferentProductsCannotReplaceEachOtherAsync),
			("product-catalog-presets-are-independent", ProductCatalogPresetsAreIndependentAsync),
			("versioned-layout-and-runtime-paths-coexist", VersionedLayoutAndRuntimePathsCoexistAsync),
			("custom-product-definition-builds-and-installs", CustomProductDefinitionBuildsAndInstallsAsync),
			("optional-component-removal-preserves-user-files", OptionalComponentRemovalPreservesUserFilesAsync),
		};
		try
		{
			foreach (var test in tests)
			{
				await test.Run();
				Console.WriteLine($"PASS {test.Name}");
			}

			return 0;
		}
		catch (Exception exception)
		{
			Console.Error.WriteLine(exception);
			return 1;
		}
	}

	private static Task InstalledApplicationsTransactionAsync()
	{
		var registry = new MemoryAssociationRegistry();
		var root = Path.Combine(Path.GetTempPath(), "VeroScript 中文 App Test");
		var old = new InstalledApplicationEntry(Guid.NewGuid().ToString(), "VeroScript Runtime", "0.2.1",
			Path.Combine(root, "old", InstallerConstants.InstallRecordFileName), new string('a', 64));
		var next = new InstalledApplicationEntry(Guid.NewGuid().ToString(), "VeroScript Runtime", "0.3.1",
			Path.Combine(root, "new", InstallerConstants.InstallRecordFileName), new string('b', 64));
		const string prefix = @"Software\Microsoft\Windows\CurrentVersion\Uninstall\VeroScript-";
		var oldKey = prefix + Guid.Parse(old.InstallationId).ToString("N");
		var newKey = prefix + Guid.Parse(next.InstallationId).ToString("N");
		InstalledApplications.Apply(registry, InstalledApplications.Prepare(registry, null, old)!);
		var command = registry.Read(oldKey, "UninstallString")!.Data;
		Expect(command.StartsWith('"') && command.EndsWith($"\"{old.RecordPath}\"", StringComparison.Ordinal),
			"The registered maintenance path and record were not safely quoted.");
		var change = InstalledApplications.Prepare(registry, old, next)!;
		InstalledApplications.Apply(registry, change);
		Expect(registry.Read(oldKey, "DisplayVersion") is null && registry.Read(newKey, "DisplayVersion")?.Data == "0.3.1",
			"Update left a duplicate Installed Apps entry.");
		InstalledApplications.Undo(registry, change);
		Expect(!registry.KeyExists(newKey) && registry.Read(oldKey, "DisplayVersion")?.Data == "0.2.1",
			"Rollback did not restore exactly the old Installed Apps entry.");
		registry.WriteString(oldKey, "DisplayName", "Manually edited");
		var remove = InstalledApplications.Prepare(registry, old, null)!;
		InstalledApplications.Apply(registry, remove);
		InstalledApplications.FinishRemoval(registry, remove);
		Expect(registry.Read(oldKey, "DisplayName")?.Data == "Manually edited"
			&& registry.Read(oldKey, "UninstallString") is null, "Uninstall removed an external edit or left its owned command.");
		return Task.CompletedTask;
	}

	private static async Task InstalledApplicationRemovalRollsBackAsync()
	{
		await WithBundleAsync(async context =>
		{
			var destination = Path.Combine(context.Root, "installed-apps-rollback", "runtime");
			var record = Path.Combine(destination, InstallerConstants.InstallRecordFileName);
			var entry = new InstalledApplicationEntry(Guid.NewGuid().ToString(), "VeroScript Runtime", "0.3.1",
				record, new string('a', 64));
			var key = @"Software\Microsoft\Windows\CurrentVersion\Uninstall\VeroScript-" + Guid.Parse(entry.InstallationId).ToString("N");
			const string owner = "VeroScriptInstallationId";
			var registry = new MemoryAssociationRegistry();
			InstalledApplications.Apply(registry, InstalledApplications.Prepare(registry, null, entry)!);
			registry.WriteString(key, "DisplayName", "User-edited name");
			registry.WriteString(key, "UserField", "User note");
			var command = registry.Read(key, "UninstallString");
			var change = InstalledApplications.Prepare(registry, entry, null)!;
			var pending = TransactionFixture(destination, originalExisted: true);
			var journal = Path.Combine(Path.GetDirectoryName(destination)!, $".veroscript-transaction-{pending.Id}.json");
			await using (var transaction = await InstallerTransaction.BeginAsync(pending.Id, "uninstall", [pending.Component], CancellationToken.None))
			{
				await transaction.RecordInstalledApplicationIntentAsync(change, CancellationToken.None);
				using var cancelled = new CancellationTokenSource();
				registry.OnDelete = (_, name) => { if (name == "UninstallString") cancelled.Cancel(); };
				InstalledApplications.Apply(registry, change);
				Expect(registry.Read(key, owner)?.Data == entry.InstallationId && registry.Read(key, "UninstallString") is null,
					"Uninstall retired its ownership proof before durable commit.");
				await ExpectThrowsAsync<OperationCanceledException>(() => transaction.MarkCommittedAsync(cancelled.Token));
				registry.OnDelete = null;
				await transaction.TryRollbackAsync(new FakePathIntegration(), registry);
			}
			Expect(registry.Read(key, "UninstallString") == command
				&& registry.Read(key, "DisplayName")?.Data == "User-edited name"
				&& registry.Read(key, "UserField")?.Data == "User note" && !File.Exists(journal),
				"Rollback lost the Installed Apps entry or overwrote user fields.");

			await using (var transaction = await InstallerTransaction.BeginAsync(pending.Id, "uninstall", [pending.Component], CancellationToken.None))
			{
				await transaction.RecordInstalledApplicationIntentAsync(change, CancellationToken.None);
				InstalledApplications.Apply(registry, change);
			}
			registry.WriteString(key, owner, "another owner");
			await ExpectThrowsAsync<IOException>(() => InstallerTransaction.RecoverForRootsAsync([destination],
				new FakePathIntegration(), CancellationToken.None, registry), InstallerError.InstalledApplicationRecoveryUncertain);
			Expect(File.Exists(journal) && registry.Read(key, owner)?.Data == "another owner"
				&& registry.Read(key, "UserField")?.Data == "User note" && registry.Read(key, "UninstallString") is null,
				"Recovery discarded its journal or rewrote a competing owner.");
		});
	}

	private static async Task InstallationProbeIsReadOnlyAsync()
	{
		var root = Path.Combine(Path.GetTempPath(), $"veroscript-probe-{Guid.NewGuid():N}");
		var destination = Path.Combine(root, "Runtime", "0.1.1");
		var marker = Path.Combine(destination, InstallerConstants.InstallRecordFileName);
		var engine = new InstallerEngine(new FakePathIntegration());
		Directory.CreateDirectory(destination);
		try
		{
			await File.WriteAllTextAsync(Path.Combine(destination, "veroscript.exe"), "portable fixture");
			Expect((await engine.ProbeInstallationAsync(marker)).State == InstallationProbeState.Missing,
				"A portable runtime must not be adopted from files or PATH.");
			var record = new InstallationRecord
			{
				SchemaVersion = InstallerConstants.InstallRecordSchemaVersion,
				InstallationId = Guid.NewGuid().ToString(),
				ProductName = "VeroScript Runtime",
				ProductVersion = "0.1.1",
				Platform = PlatformInfo.CurrentPlatform,
				Architecture = PlatformInfo.CurrentArchitecture,
				ManifestFingerprint = new string('a', 64),
				Components = [new() { Id = InstallerConstants.RuntimeComponentId, RootPath = destination, Files = ["veroscript.exe"] }],
			};
			await InstallerJson.WriteAsync(marker, record, CancellationToken.None);
			var manifest = new InstallerManifest
			{
				ProductVersion = "0.3.1",
				Platform = record.Platform,
				Architecture = record.Architecture,
				Components = [new() { Id = InstallerConstants.RuntimeComponentId, InstallDirectory = "Runtime/0.3.1" }],
			};
			var results = await InstallationDiscovery.FindAsync(engine, manifest, [root], []);
			Expect(results.Count == 1 && results[0].Record?.InstallationId == record.InstallationId,
				"The versioned historical record was not found.");
			var id = Guid.NewGuid().ToString("N");
			var stage = Path.Combine(root, "Runtime", $".0.1.1.veroscript-stage-{id}");
			var backup = Path.Combine(root, "Runtime", $".0.1.1.veroscript-backup-{id}");
			await using (await InstallerTransaction.BeginAsync(id, "install",
				[new(destination, destination, stage, backup, true)], CancellationToken.None))
			{
				Expect((await engine.ProbeInstallationAsync(marker)).State == InstallationProbeState.Busy,
					"An active installation lock was not visible.");
			}
			Directory.Move(destination, backup);
			var journal = Path.Combine(root, "Runtime", $".veroscript-transaction-{id}.json");
			Expect((await engine.ProbeInstallationAsync(marker)).State == InstallationProbeState.RecoveryRequired
				&& !File.Exists(marker) && Directory.Exists(backup) && File.Exists(journal),
				"Probing an interrupted old installation must not recover it.");
			await ExpectThrowsAsync<IOException>(() => engine.LoadRecordAsync(marker), InstallerError.RecoveryRequired);
			Expect(!File.Exists(marker) && Directory.Exists(backup) && File.Exists(journal), "Reading recovered a transaction.");
			var recovery = await engine.ProbeInstallationAsync(marker);
			var pending = await File.ReadAllTextAsync(journal);
			await File.WriteAllTextAsync(journal, pending.Replace("\"State\": \"prepared\"", "\"State\": \"committed\"", StringComparison.Ordinal));
			await ExpectThrowsAsync<IOException>(() => engine.RecoverInstallationAsync(recovery), InstallerError.RecoveryRequired);
			Expect(!File.Exists(marker) && Directory.Exists(backup) && File.Exists(journal), "A stale recovery selection mutated the installation.");
			await File.WriteAllTextAsync(journal, pending);
			await engine.RecoverInstallationAsync(await engine.ProbeInstallationAsync(marker));
			Expect((await engine.LoadRecordAsync(marker)).InstallationId == record.InstallationId
				&& File.Exists(marker) && !Directory.Exists(backup) && !File.Exists(journal),
				"Explicit recovery did not restore the old record.");
			const string brokenJournal = """{"entries":null}""";
			await File.WriteAllTextAsync(journal, brokenJournal);
			Expect((await engine.ProbeInstallationAsync(marker)).State == InstallationProbeState.Invalid
				&& await File.ReadAllTextAsync(journal) == brokenJournal && File.Exists(marker),
				"Corrupt transaction metadata was not classified and preserved.");
		}
		finally
		{
			Directory.Delete(root, recursive: true);
		}
	}

	private static async Task BundleExcludesLocalWorkspaceSettingsAsync()
	{
		var root = Path.Combine(Path.GetTempPath(), $"veroscript-workspace-filter-{Guid.NewGuid():N}");
		try
		{
			var source = Path.Combine(root, "source");
			await WriteAsync(Path.Combine(source, "tool.txt"), "custom");
			await WriteAsync(Path.Combine(source, ".veroscript", "workspace.json"), "{}");
			await WriteAsync(Path.Combine(source, "examples", ".veroscript", "workspace.json"), "{}");
			await WriteAsync(Path.Combine(source, "examples", "keep.txt"), "keep");
			await WriteAsync(Path.Combine(source, ".veroscript-notes", "keep.txt"), "keep");
			var bundle = Path.Combine(root, "bundle");
			var manifestPath = await InstallerBundleBuilder.BuildAsync(bundle, "1.0.0", new Dictionary<string, string> { ["core"] = source }, productDefinition: CreateCustomDefinition());
			var manifest = await ManifestValidator.LoadAsync(manifestPath);
			await ManifestValidator.VerifyPayloadAsync(manifest, bundle);
			Expect(!Directory.EnumerateDirectories(bundle, ".veroscript", SearchOption.AllDirectories).Any(), "Bundle contains local workspace settings.");
			var payload = Path.Combine(bundle, "payload", "core");
			Expect(File.Exists(Path.Combine(payload, "examples", "keep.txt")) && File.Exists(Path.Combine(payload, ".veroscript-notes", "keep.txt")), "Workspace filtering removed unrelated resources.");
			Expect(File.Exists(Path.Combine(source, ".veroscript", "workspace.json")), "Packaging must not delete source workspace settings.");
		}
		finally
		{
			if (Directory.Exists(root))
			{
				Directory.Delete(root, recursive: true);
			}
		}
	}

	private static async Task FunctionalInstallerOmitsAuxiliaryContentAsync()
	{
		var root = Path.Combine(Path.GetTempPath(), $"veroscript-functional-installer-{Guid.NewGuid():N}");
		try
		{
			var source = Path.Combine(root, "source");
			foreach (var name in new[]
			{
				"tool.txt",
				"README.md",
				"licenses/vendor/LICENSE.md",
				"assets/en-US.json",
				"Docs/manual.md",
				"Standards/PACKAGING.md",
				"Examples/main.vs"
			}

			)
			{
				await WriteAsync(Path.Combine(source, name), name);
			}

			var bundle = Path.Combine(root, "bundle");
			var path = await InstallerBundleBuilder.BuildAsync(bundle, "1.0.0", new Dictionary<string, string> { ["core"] = source, ["docs"] = source, ["examples"] = source }, productDefinition: CreateCustomDefinition(), functionalPayloadOnly: true);
			var manifest = await ManifestValidator.LoadAsync(path);
			Expect(manifest.Components.Count == 1 && manifest.Components[0].Id == "core", "Auxiliary options remain.");
			var payload = Path.Combine(bundle, "payload/core");
			Expect(!File.Exists(Path.Combine(payload, "README.md")) && File.Exists(Path.Combine(payload, "licenses/vendor/LICENSE.md")), "README remains or legal notices were removed.");
			Expect(new[] { "Docs", "Examples", "Standards" }.All(name => !Directory.Exists(Path.Combine(payload, name))), "Auxiliary content remains in a functional payload.");
			Expect(File.Exists(Path.Combine(source, "Docs/manual.md")), "Source documentation was modified.");
		}
		finally
		{
			if (Directory.Exists(root))
			{
				Directory.Delete(root, recursive: true);
			}
		}
	}

	private static async Task ModulesDoNotProvideInstallersAsync()
	{
		var root = Path.Combine(Path.GetTempPath(), $"veroscript-module-policy-{Guid.NewGuid():N}");
		var sources = new Dictionary<string, string>
		{
			["jit-backend"] = Path.Combine(root, "source")
		};
		await ExpectThrowsAsync<InvalidOperationException>(() => InstallerBundleBuilder.BuildAsync(Path.Combine(root, "jit"), "1.0.0", sources, profileId: "jit-asmjit"));
		var future = InstallerProductCatalog.Get("runtime")with
		{
			ProfileId = "future-module",
			ProductId = "dev.veroscript.future",
			ReleaseGroup = "Modules",
		};
		await ExpectThrowsAsync<InvalidOperationException>(() => InstallerBundleBuilder.BuildAsync(Path.Combine(root, "future"), "1.0.0", sources, productDefinition: future));
		Expect(!Directory.Exists(root), "Rejected module packaging must not create output directories.");
		Expect(InstallerProductCatalog.Get("jit-asmjit").Components.ContainsKey("jit-backend"), "Historical JIT profiles must remain readable.");
	}

	private static async Task VersionedLayoutAndRuntimePathsCoexistAsync()
	{
		Expect(InstallerProductCatalog.Get("core-sdk").Components["sdk"].InstallDirectory == "SDK/Core/{version}", "Core SDK layout");
		Expect(InstallerProductCatalog.Get("jit-asmjit").Components["jit-backend"].InstallDirectory == "Jit/asmjit/{version}", "JIT layout");
		Expect(InstallerProductCatalog.All.Where(product => product.ProfileId != "runtime").All(product => product.PathComponentId is null), "Only Runtime may own PATH");
		await WithBundleAsync(async context =>
		{
			var paths = new FakePathIntegration();
			var engine = new InstallerEngine(paths);
			var records = new List<string>();
			var destinations = new List<string>();
			foreach (var version in new[]
			{
				"0.1.1",
				"0.1.2"
			}

			)
			{
				var bundle = Path.Combine(context.Root, "bundle-" + version);
				var manifestPath = await InstallerBundleBuilder.BuildAsync(bundle, version, new Dictionary<string, string> { ["runtime"] = context.RuntimeSource }, profileId: "runtime");
				var manifest = await ManifestValidator.LoadAsync(manifestPath);
				var component = manifest.Components.Single();
				Expect(component.InstallDirectory == "Runtime/" + version, "Version placeholder was not rendered");
				var destination = Path.Combine(context.Root, "chosen-drive", component.InstallDirectory);
				var installed = await engine.InstallAsync(new InstallOptions { ManifestPath = manifestPath, PayloadRoot = bundle, SelectedComponents = new HashSet<string> { "runtime" }, ComponentDestinations = new Dictionary<string, string> { ["runtime"] = destination }, AddToUserPath = true, });
				records.Add(installed.InstallRecordPaths.Single());
				destinations.Add(destination);
			}

			Expect(destinations.All(paths.Contains), "Multiple Runtime paths did not coexist");
			await engine.UninstallAsync(records[0]);
			Expect(!paths.Contains(destinations[0]) && paths.Contains(destinations[1]) && File.Exists(Path.Combine(destinations[1], ToolName("veroscript"))), "Uninstall affected another Runtime version");
		});
	}

	private static Task ProductCatalogPresetsAreIndependentAsync()
	{
		var profiles = InstallerProductCatalog.All;
		Expect(profiles.Count == 8, "Installer catalog must contain the eight supported products.");
		Expect(profiles.Select(profile => profile.ProfileId).Distinct(StringComparer.Ordinal).Count() == profiles.Count, "Installer profile ids are not unique.");
		Expect(profiles.Select(profile => profile.ProductId).Distinct(StringComparer.Ordinal).Count() == profiles.Count, "Installer product ids are not independent.");
		foreach (var requiredProfile in new[]
		{
			"runtime",
			"interop",
			"core-sdk",
			"cpp",
			"csharp",
			"python",
			"web"
		}

		)
		{
			Expect(profiles.Any(profile => profile.ProfileId == requiredProfile), $"Missing profile '{requiredProfile}'.");
		}

		Expect(InstallerProductCatalog.Get("runtime").PathComponentId == "runtime", "Runtime profile does not declare PATH ownership.");
		var sdk = InstallerProductCatalog.Get("core-sdk");
		Expect(sdk.Components.TryGetValue("examples", out var sdkExamples) && !sdkExamples.Required && !sdkExamples.DefaultSelected, "Core SDK examples must be an optional component.");
		if (OperatingSystem.IsWindows())
		{
			var cppRuntime = InstallerProductCatalog.Get("cpp").Components["cpp-runtime"];
			Expect(cppRuntime.RequiredFiles?.Contains("include/Cpp/VeroScriptSession.h", StringComparer.Ordinal) == true, "The C++ installer does not require the public session API header.");
			Expect(cppRuntime.RequiredFiles?.Contains("lib/cmake/VeroScriptCpp/VeroScriptCppConfig.cmake", StringComparer.Ordinal) == true, "The C++ installer does not require its CMake package configuration.");
			var cppTools = InstallerProductCatalog.Get("cpp").Components["cpp-tools"];
			foreach (var requiredTool in new[]
			{
				"include/CppFrontend/VeroScriptCppFrontend.h",
				"include/CppBindGen/VeroScriptCppBindGen.h",
				"include/CppTranspiler/VeroScriptCppTranspiler.h",
				"lib/VeroScriptCppFrontend.lib",
				"lib/VeroScriptCppBindGenLib.lib",
				"lib/VeroScriptCppTranspilerLib.lib",
				"bin/VeroScriptCppBindGen.exe",
				"bin/VeroScriptCppTranspiler.exe",
			}

			)
			{
				Expect(cppTools.RequiredFiles?.Contains(requiredTool, StringComparer.Ordinal) == true, $"The C++ installer does not require '{requiredTool}'.");
			}

			var csharpRuntime = InstallerProductCatalog.Get("csharp").Components["csharp-runtime"];
			Expect(csharpRuntime.RequiredFiles?.Any(path => path.EndsWith("VeroScriptInterop.dll", StringComparison.Ordinal)) == true, "The C# installer does not require its native Interop runtime.");
			var pythonRuntime = InstallerProductCatalog.Get("python").Components["python-runtime"];
			Expect(pythonRuntime.RequiredFiles?.Contains("Lib/site-packages/veroscript/_veroscript.pyi", StringComparer.Ordinal) == true, "The Python installer does not require its public type stub.");
			var coreSdk = InstallerProductCatalog.Get("core-sdk").Components["sdk"];
			foreach (var requiredHeader in new[]
			{
				"VeroScriptJit.h",
				"VeroScriptRun.h",
				"VeroScriptValue.h",
				"VeroScriptVm.h"
			}

			)
			{
				Expect(coreSdk.RequiredFiles?.Contains("include/Script/" + requiredHeader, StringComparer.Ordinal) == true, $"The Core SDK installer does not require {requiredHeader}.");
			}
		}

		return Task.CompletedTask;
	}

	private static Task LinuxInstallRootHonorsXdgAsync()
	{
		if (!OperatingSystem.IsLinux())
		{
			return Task.CompletedTask;
		}

		var previous = Environment.GetEnvironmentVariable("XDG_DATA_HOME");
		try
		{
			var data = Path.Combine(Path.GetTempPath(), "veroscript-xdg-test");
			Environment.SetEnvironmentVariable("XDG_DATA_HOME", data);
			Expect(PlatformInfo.GetDefaultRuntimeInstallDirectory() == Path.Combine(data, "VeroScript"), "Runtime installation ignored XDG_DATA_HOME.");
			var root = new InstallerRootDefinition
			{
				Kind = InstallerRootKinds.Developer,
				DirectoryName = "SDK",
				IncludeVersion = true
			};
			Expect(PlatformInfo.GetDefaultInstallDirectory(root, "1.0.0") == Path.Combine(data, "SDK", "1.0.0"), "Product installation ignored XDG_DATA_HOME.");
			Environment.SetEnvironmentVariable("XDG_DATA_HOME", "relative-data");
			Expect(Path.IsPathFullyQualified(PlatformInfo.GetUserDataDirectory()) && PlatformInfo.GetUserDataDirectory().EndsWith(Path.Combine(".local", "share"), StringComparison.Ordinal), "Relative XDG_DATA_HOME must fall back to the established user data directory.");
		}
		finally
		{
			Environment.SetEnvironmentVariable("XDG_DATA_HOME", previous);
		}

		return Task.CompletedTask;
	}

	private static async Task UnixPythonRequiresNativeInteropAsync()
	{
		if (OperatingSystem.IsWindows())
		{
			return;
		}

		var root = Path.Combine(Path.GetTempPath(), $"veroscript-unix-payload-{Guid.NewGuid():N}");
		try
		{
			var source = Path.Combine(root, "source");
			var package = Path.Combine(source, "lib", "python3.13", "site-packages", "veroscript");
			foreach (var name in new[]
			{
				"__init__.py",
				"_veroscript.pyi",
				"py.typed",
				"_veroscript.cpython-313.so"
			}

			)
			{
				await WriteAsync(Path.Combine(package, name), "fixture");
			}

			var sources = new Dictionary<string, string>
			{
				["python-runtime"] = source
			};
			await ExpectThrowsAsync<InvalidDataException>(() => InstallerBundleBuilder.BuildAsync(Path.Combine(root, "missing-native"), "1.0.0", sources, profileId: "python"));
			var shared = OperatingSystem.IsMacOS() ? "libVeroScriptInterop.dylib" : "libVeroScriptInterop.so";
			await WriteAsync(Path.Combine(package, shared), "native");
			var manifest = await InstallerBundleBuilder.BuildAsync(Path.Combine(root, "complete"), "1.0.0", sources, profileId: "python");
			await ManifestValidator.LoadAsync(manifest);
			Expect(InstallerProductCatalog.Get("interop").Components["interop-sdk"].RequiredFiles?.Contains("lib/" + shared) == true, "Unix Interop profile must require its native library.");
		}
		finally
		{
			if (Directory.Exists(root))
			{
				Directory.Delete(root, recursive: true);
			}
		}
	}

	private static async Task CustomProductDefinitionBuildsAndInstallsAsync()
	{
		var root = Path.Combine(Path.GetTempPath(), $"veroscript-custom-installer-{Guid.NewGuid():N}");
		try
		{
			var source = Path.Combine(root, "source");
			await WriteAsync(Path.Combine(source, "tool.txt"), "custom");
			var definition = CreateCustomDefinition();
			var bundle = Path.Combine(root, "bundle");
			var manifestPath = await InstallerBundleBuilder.BuildAsync(bundle, "1.0.0", new Dictionary<string, string> { ["core"] = source }, productDefinition: definition);
			var manifest = await ManifestValidator.LoadAsync(manifestPath);
			Expect(manifest.ProductId == definition.ProductId && manifest.Components.Single().Required, "Custom product metadata was not preserved.");
			var destination = Path.Combine(root, "installed", "Core");
			var engine = new InstallerEngine(new FakePathIntegration());
			var installed = await engine.InstallAsync(new InstallOptions { ManifestPath = manifestPath, PayloadRoot = bundle, SelectedComponents = new HashSet<string> { "core" }, ComponentDestinations = new Dictionary<string, string> { ["core"] = destination }, });
			Expect(await File.ReadAllTextAsync(Path.Combine(destination, "tool.txt")) == "custom", "Custom component was not installed.");
			var record = await engine.LoadRecordAsync(installed.InstallRecordPaths.Single());
			Expect(record.ProductName == definition.ProductName && record.LocalizedNames.TryGetValue("zh-CN", out var localizedName) && localizedName == "娴嬭瘯浜у搧", "Custom product display identity was not preserved for uninstall.");
		}
		finally
		{
			if (Directory.Exists(root))
			{
				Directory.Delete(root, recursive: true);
			}
		}
	}

	private static async Task OptionalComponentRemovalPreservesUserFilesAsync()
	{
		var root = Path.Combine(Path.GetTempPath(), $"veroscript-module-removal-{Guid.NewGuid():N}");
		try
		{
			var coreSource = Path.Combine(root, "core-source");
			var extrasSource = Path.Combine(root, "extras-source");
			await WriteAsync(Path.Combine(coreSource, "core.txt"), "core");
			await WriteAsync(Path.Combine(extrasSource, "owned.txt"), "owned");
			var definition = CreateCustomDefinition(includeExtras: true);
			var bundle = Path.Combine(root, "bundle");
			var manifestPath = await InstallerBundleBuilder.BuildAsync(bundle, "1.0.0", new Dictionary<string, string> { ["core"] = coreSource, ["extras"] = extrasSource }, productDefinition: definition);
			var coreDestination = Path.Combine(root, "installed", "Core");
			var extrasDestination = Path.Combine(root, "installed", "Extras");
			var engine = new InstallerEngine(new FakePathIntegration());
			var installed = await engine.InstallAsync(new InstallOptions { ManifestPath = manifestPath, PayloadRoot = bundle, SelectedComponents = new HashSet<string> { "core", "extras" }, ComponentDestinations = new Dictionary<string, string> { ["core"] = coreDestination, ["extras"] = extrasDestination, }, });
			await WriteAsync(Path.Combine(extrasDestination, "user.txt"), "keep");
			var updated = await engine.InstallAsync(new InstallOptions { ManifestPath = manifestPath, PayloadRoot = bundle, SelectedComponents = new HashSet<string> { "core" }, ComponentDestinations = new Dictionary<string, string> { ["core"] = coreDestination }, ExistingInstallRecordPath = installed.InstallRecordPaths.First(path => Path.GetDirectoryName(path) == coreDestination), });
			Expect(!File.Exists(Path.Combine(extrasDestination, "owned.txt")), "Deselected optional component retained installer-owned files.");
			Expect(await File.ReadAllTextAsync(Path.Combine(extrasDestination, "user.txt")) == "keep", "Deselecting an optional component removed a user-owned file.");
			Expect(!File.Exists(Path.Combine(extrasDestination, InstallerConstants.InstallRecordFileName)), "Deselected component retained an installation marker.");
			var record = await engine.LoadRecordAsync(updated.InstallRecordPaths.Single());
			Expect(record.Components.Select(component => component.Id).SequenceEqual(["core"]), "Updated record retained a deselected optional component.");
		}
		finally
		{
			if (Directory.Exists(root))
			{
				Directory.Delete(root, recursive: true);
			}
		}
	}

	private static InstallerProductDefinition CreateCustomDefinition(bool includeExtras = false)
	{
		var components = new Dictionary<string, InstallerComponentDefinition>(StringComparer.Ordinal)
		{
			["core"] = new("core", "Core", "Required core.", "Core", Required: true),
		};
		if (includeExtras)
		{
			components["extras"] = new("extras", "Extras", "Optional content.", "Extras", DefaultSelected: false);
		}

		return new InstallerProductDefinition("custom-test", "dev.veroscript.test-product", "Test Product", "Test installer product.", InstallerRootKinds.Developer, "Test Product", false, components, LocalizedNames: new Dictionary<string, string> { ["zh-CN"] = "娴嬭瘯浜у搧" });
	}

	private static async Task EmbeddedBundleRoundTripsAsync()
	{
		await WithBundleAsync(async context =>
		{
			var archivePath = Path.Combine(context.Root, "embedded-bundle.zip");
			ZipFile.CreateFromDirectory(context.Bundle, archivePath, CompressionLevel.Optimal, includeBaseDirectory: false);
			var extracted = Path.Combine(context.Root, "extracted-bundle");
			await using var archive = File.OpenRead(archivePath);
			var manifestPath = await InstallerBundleArchive.ExtractAndVerifyAsync(archive, extracted);
			Expect(File.Exists(manifestPath), "The embedded manifest was not extracted.");
			Expect(File.Exists(Path.Combine(extracted, "payload", InstallerConstants.RuntimeComponentId, ToolName("veroscript"))), "The embedded runtime payload was not extracted.");
		});
	}

	private static async Task SingleFileContentIsBoundAsync()
	{
		await WithBundleAsync(async context =>
		{
			var path = Path.Combine(context.Root, EmbeddedInstallerBundle.ResourceName + ".0000");
			ZipFile.CreateFromDirectory(context.Bundle, path, CompressionLevel.Optimal, includeBaseDirectory: false);
			string hash;
			using (var input = File.OpenRead(path))
			{
				hash = Convert.ToHexString(SHA256.HashData(input));
			}
			using (var stream = EmbeddedInstallerBundle.OpenBundledFile(context.Root, hash))
			{
				Expect(stream.Position == 0, "Content verification did not rewind the archive.");
				var manifest = await InstallerBundleArchive.ExtractAndVerifyAsync(stream, Path.Combine(context.Root, "single-file-extracted"));
				Expect(File.Exists(manifest), "Verified single-file content could not be extracted.");
			}
			ExpectThrows<InvalidDataException>(() => EmbeddedInstallerBundle.OpenBundledFile(context.Root, "invalid").Dispose());
			ExpectThrows<InvalidDataException>(() => EmbeddedInstallerBundle.OpenBundledFile(context.Root, "AB").Dispose());
			await File.AppendAllTextAsync(path, "modified after publication");
			ExpectThrows<InvalidDataException>(() => EmbeddedInstallerBundle.OpenBundledFile(context.Root, hash).Dispose());
			File.Delete(path);
			ExpectThrows<FileNotFoundException>(() => EmbeddedInstallerBundle.OpenBundledFile(context.Root, hash).Dispose());
		});
	}

	private static async Task ExternalContentIsBoundAsync()
	{
		await WithBundleAsync(async context =>
		{
			var path = Path.Combine(context.Root, EmbeddedInstallerBundle.ExternalBundleName);
			ZipFile.CreateFromDirectory(context.Bundle, path, CompressionLevel.Optimal, includeBaseDirectory: false);
			string hash;
			using (var input = File.OpenRead(path))
			{
				hash = Convert.ToHexString(SHA256.HashData(input));
			}
			using (var stream = EmbeddedInstallerBundle.OpenExternalFile(context.Root, hash))
			{
				Expect(stream.Position == 0 && stream.CanSeek, "Verified external content did not rewind.");
				var manifest = await InstallerBundleArchive.ExtractAndVerifyAsync(stream, Path.Combine(context.Root, "external-extracted"));
				Expect(File.Exists(manifest), "External content did not use the regular installer bundle reader.");
			}
			ExpectThrows<InvalidDataException>(() => EmbeddedInstallerBundle.OpenExternalFile(context.Root, "invalid").Dispose());
			await File.AppendAllTextAsync(path, "modified after publication");
			ExpectThrows<InvalidDataException>(() => EmbeddedInstallerBundle.OpenExternalFile(context.Root, hash).Dispose());
			File.Delete(path);
			ExpectThrows<FileNotFoundException>(() => EmbeddedInstallerBundle.OpenExternalFile(context.Root, hash).Dispose());
			await File.WriteAllBytesAsync(path, []);
			ExpectThrows<InvalidDataException>(() => EmbeddedInstallerBundle.OpenExternalFile(context.Root, hash).Dispose());
		});
	}

	private static async Task SingleFileContentRejectsLinksAsync()
	{
		await WithBundleAsync(async context =>
		{
			var target = Path.Combine(context.Root, "linked-payload.zip");
			await File.WriteAllTextAsync(target, "payload");
			var hash = Convert.ToHexString(SHA256.HashData(await File.ReadAllBytesAsync(target)));
			var path = Path.Combine(context.Root, EmbeddedInstallerBundle.ResourceName + ".0000");
			try
			{
				File.CreateSymbolicLink(path, target);
			}
			catch (UnauthorizedAccessException) when (OperatingSystem.IsWindows())
			{
				Console.WriteLine("SKIP linked single-file content: Windows requires symbolic-link permission.");
				return;
			}
			catch (IOException error) when (OperatingSystem.IsWindows() && (error.HResult & 0xffff) == 1314)
			{
				Console.WriteLine("SKIP linked single-file content: Windows requires symbolic-link permission.");
				return;
			}
			try
			{
				ExpectThrows<InvalidDataException>(() => EmbeddedInstallerBundle.OpenBundledFile(context.Root, hash).Dispose());
				File.Delete(target);
				ExpectThrows<InvalidDataException>(() => EmbeddedInstallerBundle.OpenBundledFile(context.Root, hash).Dispose());
			}
			finally
			{
				File.Delete(path);
			}
		});
	}

	private static async Task SingleFileContentSeeksAcrossPartsAsync()
	{
		await WithBundleAsync(async context =>
		{
			var archive = Path.Combine(context.Root, "parts-source.zip");
			ZipFile.CreateFromDirectory(context.Bundle, archive, CompressionLevel.Optimal, includeBaseDirectory: false);
			var bytes = await File.ReadAllBytesAsync(archive);
			var split = bytes.Length / 2;
			var first = Path.Combine(context.Root, EmbeddedInstallerBundle.ResourceName + ".0000");
			var second = Path.Combine(context.Root, EmbeddedInstallerBundle.ResourceName + ".0001");
			await File.WriteAllBytesAsync(first, bytes[..split]);
			await File.WriteAllBytesAsync(second, bytes[split..]);
			var hash = Convert.ToHexString(SHA256.HashData(bytes));
			using (var stream = EmbeddedInstallerBundle.OpenBundledFile(context.Root, hash, 2))
			{
				Expect(stream.Length == bytes.Length && stream.CanSeek, "Content parts do not expose a seekable archive.");
				stream.Seek(split - 3, SeekOrigin.Begin);
				var boundary = new byte[6];
				stream.ReadExactly(boundary);
				Expect(boundary.AsSpan().SequenceEqual(bytes.AsSpan(split - 3, 6)), "Reading across content parts changed data.");
				stream.Seek(-4, SeekOrigin.End);
				Expect(stream.ReadByte() == bytes[^4], "Seeking from the archive end failed.");
				stream.Position = 0;
				await InstallerBundleArchive.ExtractAndVerifyAsync(stream, Path.Combine(context.Root, "parts-extracted"));
			}
			ExpectThrows<InvalidDataException>(() => EmbeddedInstallerBundle.OpenBundledFile(context.Root, hash, 0).Dispose());
			ExpectThrows<InvalidDataException>(() => EmbeddedInstallerBundle.OpenBundledFile(context.Root, hash, 33).Dispose());
			File.Delete(second);
			ExpectThrows<FileNotFoundException>(() => EmbeddedInstallerBundle.OpenBundledFile(context.Root, hash, 2).Dispose());
			// A failed open must release the first part as well.
			using var exclusive = new FileStream(first, FileMode.Open, FileAccess.ReadWrite, FileShare.None);
		});
	}

	private static async Task EmbeddedBundleRejectsPathTraversalAsync()
	{
		var root = Path.Combine(Path.GetTempPath(), $"veroscript-installer-archive-test-{Guid.NewGuid():N}");
		try
		{
			await using var stream = new MemoryStream();
			using (var archive = new ZipArchive(stream, ZipArchiveMode.Create, leaveOpen: true))
			{
				var entry = archive.CreateEntry("../escape.txt");
				await using var output = entry.Open();
				await output.WriteAsync("escape"u8.ToArray());
			}

			stream.Position = 0;
			await ExpectThrowsAsync<InvalidDataException>(() => InstallerBundleArchive.ExtractAndVerifyAsync(stream, Path.Combine(root, "bundle")));
			Expect(!File.Exists(Path.Combine(root, "escape.txt")), "Archive traversal wrote outside its root.");
		}
		finally
		{
			if (Directory.Exists(root))
			{
				Directory.Delete(root, recursive: true);
			}
		}
	}

	private static async Task EmbeddedBundleRejectsLinkedDestinationAsync()
	{
		await WithBundleAsync(async context =>
		{
			var target = Path.Combine(context.Root, "external-target");
			var destination = Path.Combine(context.Root, "linked-destination");
			Directory.CreateDirectory(target);
			try
			{
				Directory.CreateSymbolicLink(destination, target);
			}
			catch (UnauthorizedAccessException)when (OperatingSystem.IsWindows())
			{
				Console.WriteLine("SKIP linked destination: Windows requires symbolic-link permission.");
				return;
			}
			catch (IOException exception)when (OperatingSystem.IsWindows() && (exception.HResult & 0xffff) == 1314)
			{
				Console.WriteLine("SKIP linked destination: Windows requires symbolic-link permission.");
				return;
			}

			try
			{
				using var stream = new MemoryStream();
				using (var archive = new ZipArchive(stream, ZipArchiveMode.Create, leaveOpen: true))
				{
					var entry = archive.CreateEntry("outside-write.txt");
					await using var output = entry.Open();
					await output.WriteAsync("must not be written"u8.ToArray());
				}

				stream.Position = 0;
				await ExpectThrowsAsync<InvalidDataException>(() => InstallerBundleArchive.ExtractAndVerifyAsync(stream, destination));
				Expect(!Directory.EnumerateFileSystemEntries(target).Any(), "Archive extraction wrote through a linked destination.");
				Expect(new DirectoryInfo(destination).LinkTarget is not null, "Rejected archive extraction removed the destination link.");
				Directory.Delete(target);
				stream.Position = 0;
				await ExpectThrowsAsync<InvalidDataException>(() => InstallerBundleArchive.ExtractAndVerifyAsync(stream, destination));
				Expect(!Directory.Exists(target) && new DirectoryInfo(destination).LinkTarget is not null, "Archive extraction followed or removed a dangling destination link.");
			}
			finally
			{
				if (OperatingSystem.IsWindows())
				{
					Directory.Delete(destination);
				}
				else
				{
					// Unix removes a dangling directory symlink as a file.
					File.Delete(destination);
				}
			}
		});
	}

	private static async Task SdkProductInstallsIndependentComponentsAsync()
	{
		var root = Path.Combine(Path.GetTempPath(), $"veroscript-sdk-installer-test-{Guid.NewGuid():N}");
		try
		{
			var sdkSource = Path.Combine(root, "sdk-source");
			await CreateSdkSourceAsync(sdkSource);
			var bundle = Path.Combine(root, "bundle");
			var manifestPath = await InstallerBundleBuilder.BuildAsync(bundle, "1.0.0", new Dictionary<string, string> { [InstallerConstants.SdkComponentId] = sdkSource }, productId: InstallerConstants.SdkProductId, productName: "VeroScript SDK");
			var destination = Path.Combine(root, "installed", "Core");
			var result = await new InstallerEngine(new FakePathIntegration()).InstallAsync(new InstallOptions { ManifestPath = manifestPath, PayloadRoot = bundle, SelectedComponents = new HashSet<string> { InstallerConstants.SdkComponentId }, ComponentDestinations = new Dictionary<string, string> { [InstallerConstants.SdkComponentId] = destination, }, });
			var record = await new InstallerEngine().LoadRecordAsync(result.InstallRecordPaths.Single());
			Expect(record.ProductId == InstallerConstants.SdkProductId, "The SDK product id was not persisted.");
			Expect(File.Exists(Path.Combine(destination, "include", "Script", "VeroScript.h")), "The SDK header was not installed.");
			Expect(!Directory.Exists(Path.Combine(destination, "include", "Cpp")), "The Core SDK unexpectedly contains the independently packaged C++ integration.");
		}
		finally
		{
			if (Directory.Exists(root))
			{
				Directory.Delete(root, recursive: true);
			}
		}
	}

	private static async Task SdkProductInstallsDocsComponentAsync()
	{
		var root = Path.Combine(Path.GetTempPath(), $"veroscript-sdk-docs-installer-test-{Guid.NewGuid():N}");
		try
		{
			var sdkSource = Path.Combine(root, "sdk-source");
			var docsSource = Path.Combine(root, "docs-source");
			await CreateSdkSourceAsync(sdkSource);
			await CreateDocsSourceAsync(docsSource);
			var bundle = Path.Combine(root, "bundle");
			var manifestPath = await InstallerBundleBuilder.BuildAsync(bundle, "1.0.0", new Dictionary<string, string> { [InstallerConstants.SdkComponentId] = sdkSource, [InstallerConstants.DocsComponentId] = docsSource, }, productId: InstallerConstants.SdkProductId, productName: "VeroScript SDK");
			var coreDestination = Path.Combine(root, "installed", "Core");
			var docsDestination = Path.Combine(root, "installed", "Docs");
			var result = await new InstallerEngine(new FakePathIntegration()).InstallAsync(new InstallOptions { ManifestPath = manifestPath, PayloadRoot = bundle, SelectedComponents = new HashSet<string> { InstallerConstants.SdkComponentId, InstallerConstants.DocsComponentId, }, ComponentDestinations = new Dictionary<string, string> { [InstallerConstants.SdkComponentId] = coreDestination, [InstallerConstants.DocsComponentId] = docsDestination, }, });
			var record = await new InstallerEngine().LoadRecordAsync(result.InstallRecordPaths.First());
			Expect(record.Components.Count == 2, "SDK + docs install should create two component records.");
			Expect(File.Exists(Path.Combine(coreDestination, "include", "Script", "VeroScript.h")), "SDK header was not installed.");
			Expect(File.Exists(Path.Combine(docsDestination, "reference", "index.md")), "Docs index was not installed.");
		}
		finally
		{
			if (Directory.Exists(root))
			{
				Directory.Delete(root, recursive: true);
			}
		}
	}

	private static async Task DifferentProductsCannotReplaceEachOtherAsync()
	{
		await WithBundleAsync(async context =>
		{
			var destination = Path.Combine(context.Root, "shared-destination");
			await new InstallerEngine(new FakePathIntegration()).InstallAsync(new InstallOptions { ManifestPath = context.ManifestPath, PayloadRoot = context.Bundle, SelectedComponents = new HashSet<string> { InstallerConstants.RuntimeComponentId }, ComponentDestinations = new Dictionary<string, string> { [InstallerConstants.RuntimeComponentId] = destination, }, });
			var sdkSource = Path.Combine(context.Root, "sdk-source");
			await CreateSdkSourceAsync(sdkSource);
			var sdkBundle = Path.Combine(context.Root, "sdk-bundle");
			var sdkManifest = await InstallerBundleBuilder.BuildAsync(sdkBundle, "1.0.0", new Dictionary<string, string> { [InstallerConstants.SdkComponentId] = sdkSource }, productId: InstallerConstants.SdkProductId, productName: "VeroScript SDK");
			await ExpectThrowsAsync<InvalidOperationException>(() => new InstallerEngine(new FakePathIntegration()).InstallAsync(new InstallOptions { ManifestPath = sdkManifest, PayloadRoot = sdkBundle, SelectedComponents = new HashSet<string> { InstallerConstants.SdkComponentId }, ComponentDestinations = new Dictionary<string, string> { [InstallerConstants.SdkComponentId] = destination, }, }));
		});
	}

	private static async Task InstallTwoComponentsWithoutPathAsync()
	{
		await WithBundleAsync(async context =>
		{
			var pathIntegration = new FakePathIntegration();
			var runtimeDestination = Path.Combine(context.Root, "installed-runtime");
			var docsDestination = Path.Combine(context.Root, "installed-docs");
			var engine = new InstallerEngine(pathIntegration);
			var result = await engine.InstallAsync(new InstallOptions { ManifestPath = context.ManifestPath, PayloadRoot = context.Bundle, SelectedComponents = new HashSet<string>(StringComparer.Ordinal) { InstallerConstants.RuntimeComponentId, InstallerConstants.DocsComponentId, }, ComponentDestinations = new Dictionary<string, string>(StringComparer.Ordinal) { [InstallerConstants.RuntimeComponentId] = runtimeDestination, [InstallerConstants.DocsComponentId] = docsDestination, }, AddToUserPath = false, });
			Expect(pathIntegration.AddCalls == 0, "PATH must not be touched when the option is disabled.");
			Expect(File.Exists(Path.Combine(runtimeDestination, ToolName("veroscript"))), "Runtime executable was not installed.");
			Expect(File.Exists(Path.Combine(docsDestination, "reference", "index.md")), "Documentation was not installed.");
			Expect(result.InstallRecordPaths.Count == 2, "Both components need install records.");
			await engine.UninstallAsync(result.InstallRecordPaths[0]);
			Expect(pathIntegration.RemoveCalls == 0, "Uninstall must not remove a PATH entry it did not add.");
			Expect(!Directory.Exists(runtimeDestination), "Runtime directory should be removed when empty.");
			Expect(!Directory.Exists(docsDestination), "Documentation directory should be removed when empty.");
		});
	}

	private static async Task PathIsExplicitOptInAsync()
	{
		await WithBundleAsync(async context =>
		{
			var pathIntegration = new FakePathIntegration();
			var destination = Path.Combine(context.Root, "runtime-with-path");
			var engine = new InstallerEngine(pathIntegration);
			var result = await engine.InstallAsync(new InstallOptions { ManifestPath = context.ManifestPath, PayloadRoot = context.Bundle, SelectedComponents = new HashSet<string> { InstallerConstants.RuntimeComponentId }, ComponentDestinations = new Dictionary<string, string> { [InstallerConstants.RuntimeComponentId] = destination, }, AddToUserPath = true, });
			Expect(pathIntegration.AddCalls == 1 && result.PathAdded, "PATH opt-in was not recorded.");
			await engine.UninstallAsync(result.InstallRecordPaths.Single());
			Expect(pathIntegration.RemoveCalls == 1, "Installer-owned PATH entry was not removed.");
			Expect(pathIntegration.LastRemoved == Path.GetFullPath(destination), "Wrong PATH entry was removed.");
		});
	}

	private static async Task OwnedPathCanBeRemovedDuringUpdateAsync()
	{
		await WithBundleAsync(async context =>
		{
			var pathIntegration = new FakePathIntegration();
			var destination = Path.Combine(context.Root, "runtime-remove-path");
			var engine = new InstallerEngine(pathIntegration);
			await engine.InstallAsync(new InstallOptions { ManifestPath = context.ManifestPath, PayloadRoot = context.Bundle, SelectedComponents = new HashSet<string> { InstallerConstants.RuntimeComponentId }, ComponentDestinations = new Dictionary<string, string> { [InstallerConstants.RuntimeComponentId] = destination, }, AddToUserPath = true, });
			var updated = await engine.InstallAsync(CreateRuntimeOptions(context, destination));
			Expect(!updated.PathAdded, "Clearing PATH during update retained installer ownership.");
			Expect(pathIntegration.RemoveCalls == 1, "Updating with PATH disabled did not remove the owned entry.");
			Expect(pathIntegration.LastRemoved == Path.GetFullPath(destination), "Update removed the wrong PATH entry.");
			var record = await engine.LoadRecordAsync(updated.InstallRecordPaths.Single());
			Expect(!record.PathAdded && record.PathEntry is null, "Updated install record still claims a removed PATH entry.");
			await engine.UninstallAsync(updated.InstallRecordPaths.Single());
			Expect(pathIntegration.RemoveCalls == 1, "Uninstall tried to remove a PATH entry relinquished during update.");
		});
	}

	private static async Task RuntimeRelocationMovesOwnedPathAsync()
	{
		await WithBundleAsync(async context =>
		{
			var pathIntegration = new FakePathIntegration();
			var original = Path.Combine(context.Root, "runtime-old-location");
			var destination = Path.Combine(context.Root, "runtime-new-location");
			var engine = new InstallerEngine(pathIntegration);
			var installed = await engine.InstallAsync(new InstallOptions { ManifestPath = context.ManifestPath, PayloadRoot = context.Bundle, SelectedComponents = new HashSet<string> { InstallerConstants.RuntimeComponentId }, ComponentDestinations = new Dictionary<string, string> { [InstallerConstants.RuntimeComponentId] = original, }, AddToUserPath = true, });
			var userFile = Path.Combine(original, "projects", "kept.vs");
			await WriteAsync(userFile, "void main() {}\n");
			var moved = await engine.InstallAsync(new InstallOptions { ManifestPath = context.ManifestPath, PayloadRoot = context.Bundle, SelectedComponents = new HashSet<string> { InstallerConstants.RuntimeComponentId }, ComponentDestinations = new Dictionary<string, string> { [InstallerConstants.RuntimeComponentId] = destination, }, AddToUserPath = true, ExistingInstallRecordPath = installed.InstallRecordPaths.Single(), });
			Expect(!Directory.Exists(original), "Runtime relocation left the old installation directory behind.");
			Expect(File.Exists(Path.Combine(destination, ToolName("veroscript"))), "Runtime relocation did not install the runtime at the new location.");
			Expect(await File.ReadAllTextAsync(Path.Combine(destination, "projects", "kept.vs")) == "void main() {}\n", "Runtime relocation did not preserve a user-owned file.");
			Expect(pathIntegration.AddCalls == 2 && pathIntegration.RemoveCalls == 1, "Runtime relocation did not replace the PATH entry exactly once.");
			Expect(pathIntegration.LastRemoved == Path.GetFullPath(original), "Runtime relocation removed the wrong PATH entry.");
			var record = await engine.LoadRecordAsync(moved.InstallRecordPaths.Single());
			Expect(record.PathAdded && record.PathEntry == Path.GetFullPath(destination) && record.Components.Single().RootPath == Path.GetFullPath(destination), "Relocated install record does not own the new runtime and PATH location.");
			await engine.UninstallAsync(moved.InstallRecordPaths.Single());
			Expect(pathIntegration.RemoveCalls == 2 && pathIntegration.LastRemoved == Path.GetFullPath(destination), "Uninstall did not remove the relocated PATH entry.");
			Expect(File.Exists(Path.Combine(destination, "projects", "kept.vs")), "Uninstall removed a user-owned file preserved by relocation.");
		});
	}

	private static async Task RuntimeRelocationRollsBackPathAsync()
	{
		await WithBundleAsync(async context =>
		{
			var pathIntegration = new FakePathIntegration();
			var original = Path.Combine(context.Root, "rollback-path-old");
			var destination = Path.Combine(context.Root, "rollback-path-new");
			var engine = new InstallerEngine(pathIntegration);
			var installed = await engine.InstallAsync(new InstallOptions { ManifestPath = context.ManifestPath, PayloadRoot = context.Bundle, SelectedComponents = new HashSet<string> { InstallerConstants.RuntimeComponentId }, ComponentDestinations = new Dictionary<string, string> { [InstallerConstants.RuntimeComponentId] = original, }, AddToUserPath = true, });
			pathIntegration.ThrowOnRemove = true;
			await ExpectThrowsAsync<InvalidOperationException>(() => engine.InstallAsync(new InstallOptions { ManifestPath = context.ManifestPath, PayloadRoot = context.Bundle, SelectedComponents = new HashSet<string> { InstallerConstants.RuntimeComponentId }, ComponentDestinations = new Dictionary<string, string> { [InstallerConstants.RuntimeComponentId] = destination, }, AddToUserPath = true, ExistingInstallRecordPath = installed.InstallRecordPaths.Single(), }));
			Expect(Directory.Exists(original) && !Directory.Exists(destination), "A failed PATH migration changed the installed runtime location.");
			Expect(pathIntegration.Contains(original) && !pathIntegration.Contains(destination), "A failed PATH migration did not restore the original PATH state.");
			Expect(pathIntegration.UndoCalls == 1, "A failed PATH migration did not undo the newly added entry.");
			pathIntegration.ThrowOnRemove = false;
			var marker = installed.InstallRecordPaths.Single();
			await engine.RecoverInstallationAsync(await engine.ProbeInstallationAsync(marker));
			await engine.UninstallAsync(marker);
		});
	}

	private static async Task FailedUninstallRestoresFilesAndPathAsync()
	{
		await WithBundleAsync(async context =>
		{
			var pathIntegration = new FakePathIntegration();
			var destination = Path.Combine(context.Root, "failed-uninstall-runtime");
			var engine = new InstallerEngine(pathIntegration);
			var installed = await engine.InstallAsync(new InstallOptions { ManifestPath = context.ManifestPath, PayloadRoot = context.Bundle, SelectedComponents = new HashSet<string> { InstallerConstants.RuntimeComponentId }, ComponentDestinations = new Dictionary<string, string> { [InstallerConstants.RuntimeComponentId] = destination, }, AddToUserPath = true, });
			var recordPath = installed.InstallRecordPaths.Single();
			var userFile = Path.Combine(destination, "projects", "keep.vs");
			await WriteAsync(userFile, "void main() {}\n");
			pathIntegration.ThrowOnRemove = true;
			await ExpectThrowsAsync<InvalidOperationException>(() => engine.UninstallAsync(recordPath));
			Expect(File.Exists(Path.Combine(destination, ToolName("veroscript"))), "A failed uninstall removed an installer-owned file.");
			Expect(File.Exists(recordPath), "A failed uninstall removed its recovery record.");
			Expect(File.Exists(userFile), "A failed uninstall removed a user-owned file.");
			Expect(pathIntegration.Contains(destination), "A failed uninstall lost the installer-owned PATH entry.");
			pathIntegration.ThrowOnRemove = false;
			await engine.UninstallAsync(recordPath);
			Expect(File.Exists(userFile), "Successful uninstall removed a user-owned file after retry.");
		});
	}

	private static async Task InterruptedTransactionsRecoverOrFinalizeAsync()
	{
		var root = Path.Combine(Path.GetTempPath(), $"veroscript-transaction-recovery-{Guid.NewGuid():N}");
		try
		{
			var pathIntegration = new FakePathIntegration();
			var rollbackDestination = Path.Combine(root, "rollback");
			Directory.CreateDirectory(rollbackDestination);
			await WriteAsync(Path.Combine(rollbackDestination, "generation.txt"), "old");
			var rollbackId = Guid.NewGuid().ToString("N");
			var rollbackStage = Path.Combine(root, $".rollback.veroscript-stage-{rollbackId}");
			var rollbackBackup = Path.Combine(root, $".rollback.veroscript-backup-{rollbackId}");
			var interrupted = await InstallerTransaction.BeginAsync(rollbackId, "install", [new InstallerTransactionComponent(rollbackDestination, rollbackDestination, rollbackStage, rollbackBackup, OriginalExisted: true)], CancellationToken.None);
			interrupted.CreateStage(rollbackStage, CancellationToken.None);
			await WriteAsync(Path.Combine(rollbackStage, "generation.txt"), "new");
			var competingId = Guid.NewGuid().ToString("N");
			await ExpectThrowsAsync<InvalidOperationException>(() => InstallerTransaction.BeginAsync(competingId, "install", [new InstallerTransactionComponent(rollbackDestination, rollbackDestination, Path.Combine(root, $".rollback.veroscript-stage-{competingId}"), Path.Combine(root, $".rollback.veroscript-backup-{competingId}"), OriginalExisted: true)], CancellationToken.None));
			Directory.Move(rollbackDestination, rollbackBackup);
			await interrupted.SealStageAsync(rollbackStage, CancellationToken.None);
			Directory.Move(rollbackStage, rollbackDestination);
			await interrupted.DisposeAsync();
			await InstallerTransaction.RecoverForRootsAsync([rollbackDestination], pathIntegration, CancellationToken.None);
			Expect(await File.ReadAllTextAsync(Path.Combine(rollbackDestination, "generation.txt")) == "old", "Recovery did not roll back an interrupted uncommitted transaction.");
			Expect(!Directory.Exists(rollbackBackup) && !Directory.Exists(rollbackStage), "Recovery retained rollback transaction artifacts.");
			var pathDestination = Path.Combine(root, "path-intent");
			var pathId = Guid.NewGuid().ToString("N");
			var pathStage = Path.Combine(root, $".path-intent.veroscript-stage-{pathId}");
			var pathBackup = Path.Combine(root, $".path-intent.veroscript-backup-{pathId}");
			var interruptedPathChange = await InstallerTransaction.BeginAsync(pathId, "install", [new InstallerTransactionComponent(pathDestination, pathDestination, pathStage, pathBackup, OriginalExisted: false)], CancellationToken.None);
			interruptedPathChange.CreateStage(pathStage, CancellationToken.None);
			await interruptedPathChange.RecordAddedPathIntentAsync(pathDestination, CancellationToken.None);
			await pathIntegration.AddToUserPathAsync(pathDestination, CancellationToken.None);
			await interruptedPathChange.DisposeAsync();
			await InstallerTransaction.RecoverForRootsAsync([pathDestination], pathIntegration, CancellationToken.None);
			Expect(!pathIntegration.Contains(pathDestination), "Recovery did not remove a PATH entry recorded before an interrupted add.");
			Expect(!Directory.Exists(pathStage) && !Directory.Exists(pathBackup), "Recovery retained PATH transaction artifacts.");
			var rolledBackDestination = Path.Combine(root, "rolled-back-path");
			var rolledBackId = Guid.NewGuid().ToString("N");
			var rolledBackStage = Path.Combine(root, $".rolled-back-path.veroscript-stage-{rolledBackId}");
			var rolledBackBackup = Path.Combine(root, $".rolled-back-path.veroscript-backup-{rolledBackId}");
			var rolledBackTransaction = await InstallerTransaction.BeginAsync(rolledBackId, "install", [new InstallerTransactionComponent(rolledBackDestination, rolledBackDestination, rolledBackStage, rolledBackBackup, OriginalExisted: false)], CancellationToken.None);
			rolledBackTransaction.CreateStage(rolledBackStage, CancellationToken.None);
			await rolledBackTransaction.RecordAddedPathIntentAsync(rolledBackDestination, CancellationToken.None);
			await pathIntegration.AddToUserPathAsync(rolledBackDestination, CancellationToken.None);
			await pathIntegration.RemoveFromUserPathAsync(rolledBackDestination, CancellationToken.None);
			Directory.Delete(rolledBackStage, recursive: true);
			await rolledBackTransaction.DisposeAsync();
			var rolledBackJournal = Path.Combine(root, $".veroscript-transaction-{rolledBackId}.json");
			var terminalJournal = await File.ReadAllTextAsync(rolledBackJournal);
			terminalJournal = terminalJournal.Replace("\"State\": \"prepared\"", "\"State\": \"rolledback\"", StringComparison.Ordinal);
			await File.WriteAllTextAsync(rolledBackJournal, terminalJournal);
			await pathIntegration.AddToUserPathAsync(rolledBackDestination, CancellationToken.None);
			await InstallerTransaction.RecoverForRootsAsync([rolledBackDestination], pathIntegration, CancellationToken.None);
			Expect(pathIntegration.Contains(rolledBackDestination), "Recovery replayed a completed rollback and removed a later PATH entry.");
			var firstDestination = Path.Combine(root, "first-parent", "runtime");
			var secondDestination = Path.Combine(root, "second-parent", "docs");
			Directory.CreateDirectory(firstDestination);
			Directory.CreateDirectory(secondDestination);
			await WriteAsync(Path.Combine(firstDestination, "generation.txt"), "first-old");
			await WriteAsync(Path.Combine(secondDestination, "generation.txt"), "second-old");
			var multiId = Guid.NewGuid().ToString("N");
			var firstStage = Path.Combine(Path.GetDirectoryName(firstDestination)!, $".runtime.veroscript-stage-{multiId}");
			var firstBackup = Path.Combine(Path.GetDirectoryName(firstDestination)!, $".runtime.veroscript-backup-{multiId}");
			var secondStage = Path.Combine(Path.GetDirectoryName(secondDestination)!, $".docs.veroscript-stage-{multiId}");
			var secondBackup = Path.Combine(Path.GetDirectoryName(secondDestination)!, $".docs.veroscript-backup-{multiId}");
			var multiComponent = await InstallerTransaction.BeginAsync(multiId, "install", [new InstallerTransactionComponent(firstDestination, firstDestination, firstStage, firstBackup, OriginalExisted: true), new InstallerTransactionComponent(secondDestination, secondDestination, secondStage, secondBackup, OriginalExisted: true), ], CancellationToken.None);
			multiComponent.CreateStage(firstStage, CancellationToken.None);
			multiComponent.CreateStage(secondStage, CancellationToken.None);
			await WriteAsync(Path.Combine(firstStage, "generation.txt"), "first-new");
			await WriteAsync(Path.Combine(secondStage, "generation.txt"), "second-new");
			Directory.Move(firstDestination, firstBackup);
			await multiComponent.SealStageAsync(firstStage, CancellationToken.None);
			Directory.Move(firstStage, firstDestination);
			await multiComponent.DisposeAsync();
			await InstallerTransaction.RecoverForRootsAsync([secondDestination], pathIntegration, CancellationToken.None);
			Expect(await File.ReadAllTextAsync(Path.Combine(firstDestination, "generation.txt")) == "first-old" && await File.ReadAllTextAsync(Path.Combine(secondDestination, "generation.txt")) == "second-old", "Recovery did not roll back an interrupted multi-component transaction from a sibling journal.");
			Expect(!Directory.Exists(firstBackup) && !Directory.Exists(firstStage) && !Directory.Exists(secondBackup) && !Directory.Exists(secondStage), "Recovery retained multi-component transaction artifacts.");
			var splitCommitId = Guid.NewGuid().ToString("N");
			var splitFirstStage = Path.Combine(Path.GetDirectoryName(firstDestination)!, $".runtime.veroscript-stage-{splitCommitId}");
			var splitFirstBackup = Path.Combine(Path.GetDirectoryName(firstDestination)!, $".runtime.veroscript-backup-{splitCommitId}");
			var splitSecondStage = Path.Combine(Path.GetDirectoryName(secondDestination)!, $".docs.veroscript-stage-{splitCommitId}");
			var splitSecondBackup = Path.Combine(Path.GetDirectoryName(secondDestination)!, $".docs.veroscript-backup-{splitCommitId}");
			var splitCommit = await InstallerTransaction.BeginAsync(splitCommitId, "install", [new InstallerTransactionComponent(firstDestination, firstDestination, splitFirstStage, splitFirstBackup, OriginalExisted: true), new InstallerTransactionComponent(secondDestination, secondDestination, splitSecondStage, splitSecondBackup, OriginalExisted: true), ], CancellationToken.None);
			splitCommit.CreateStage(splitFirstStage, CancellationToken.None);
			splitCommit.CreateStage(splitSecondStage, CancellationToken.None);
			await WriteAsync(Path.Combine(splitFirstStage, "generation.txt"), "first-committed");
			await WriteAsync(Path.Combine(splitSecondStage, "generation.txt"), "second-committed");
			var managed = new[] { "generation.txt", InstallerConstants.InstallRecordFileName };
			await WriteAsync(Path.Combine(firstDestination, InstallerConstants.InstallRecordFileName), "first record");
			await WriteAsync(Path.Combine(secondDestination, InstallerConstants.InstallRecordFileName), "second record");
			await splitCommit.RecordBackupOwnershipAsync(splitFirstStage, managed, CancellationToken.None);
			await splitCommit.RecordBackupOwnershipAsync(splitSecondStage, managed, CancellationToken.None);
			Directory.Move(firstDestination, splitFirstBackup);
			await splitCommit.SealStageAsync(splitFirstStage, CancellationToken.None);
			Directory.Move(splitFirstStage, firstDestination);
			Directory.Move(secondDestination, splitSecondBackup);
			await splitCommit.SealStageAsync(splitSecondStage, CancellationToken.None);
			Directory.Move(splitSecondStage, secondDestination);
			await splitCommit.MarkCommittedAsync(CancellationToken.None);
			await splitCommit.DisposeAsync();
			var secondJournal = Path.Combine(Path.GetDirectoryName(secondDestination)!, $".veroscript-transaction-{splitCommitId}.json");
			var staleJournal = await File.ReadAllTextAsync(secondJournal);
			staleJournal = staleJournal.Replace("\"State\": \"committed\"", "\"State\": \"prepared\"", StringComparison.Ordinal);
			await File.WriteAllTextAsync(secondJournal, staleJournal);
			await InstallerTransaction.RecoverForRootsAsync([secondDestination], pathIntegration, CancellationToken.None);
			Expect(await File.ReadAllTextAsync(Path.Combine(firstDestination, "generation.txt")) == "first-committed" && await File.ReadAllTextAsync(Path.Combine(secondDestination, "generation.txt")) == "second-committed", "Recovery did not honor a canonical commit marker when a sibling journal was stale.");
			Expect(!Directory.Exists(splitFirstBackup) && !Directory.Exists(splitSecondBackup), "Recovery retained backups after reconciling a split commit marker.");
			var commitDestination = Path.Combine(root, "commit");
			Directory.CreateDirectory(commitDestination);
			await WriteAsync(Path.Combine(commitDestination, "generation.txt"), "old");
			var commitId = Guid.NewGuid().ToString("N");
			var commitStage = Path.Combine(root, $".commit.veroscript-stage-{commitId}");
			var commitBackup = Path.Combine(root, $".commit.veroscript-backup-{commitId}");
			var committed = await InstallerTransaction.BeginAsync(commitId, "install", [new InstallerTransactionComponent(commitDestination, commitDestination, commitStage, commitBackup, OriginalExisted: true)], CancellationToken.None);
			committed.CreateStage(commitStage, CancellationToken.None);
			await WriteAsync(Path.Combine(commitStage, "generation.txt"), "new");
			await WriteAsync(Path.Combine(commitDestination, InstallerConstants.InstallRecordFileName), "original record");
			await committed.RecordBackupOwnershipAsync(commitStage, managed, CancellationToken.None);
			Directory.Move(commitDestination, commitBackup);
			await committed.SealStageAsync(commitStage, CancellationToken.None);
			Directory.Move(commitStage, commitDestination);
			await committed.MarkCommittedAsync(CancellationToken.None);
			await committed.DisposeAsync();
			await WriteAsync(Path.Combine(commitStage, "keep.txt"), "occupied after commit");
			await ExpectThrowsAsync<IOException>(
				() => InstallerTransaction.RecoverForRootsAsync([commitDestination], pathIntegration, CancellationToken.None),
				InstallerError.RollbackStageOwnershipUncertain);
			var retainedCommitStage = Path.Combine(root, "retained-commit-stage");
			Directory.Move(commitStage, retainedCommitStage);
			await InstallerTransaction.RecoverForRootsAsync([commitDestination], pathIntegration, CancellationToken.None);
			Expect(await File.ReadAllTextAsync(Path.Combine(retainedCommitStage, "keep.txt")) == "occupied after commit",
				"Commit finalization removed an independently recreated stage.");
			Expect(await File.ReadAllTextAsync(Path.Combine(commitDestination, "generation.txt")) == "new", "Recovery rolled back a transaction whose commit marker was durable.");
			Expect(!Directory.Exists(commitBackup) && !Directory.Exists(commitStage), "Recovery retained committed transaction artifacts.");
		}
		finally
		{
			if (Directory.Exists(root))
			{
				Directory.Delete(root, recursive: true);
			}
		}
	}

	private static async Task RelocationRecoversFromOldRecordRootAsync()
	{
		await WithBundleAsync(async context =>
		{
			var pathIntegration = new FakePathIntegration();
			var engine = new InstallerEngine(pathIntegration);
			var originalDestination = Path.Combine(context.Root, "old-parent", "runtime");
			var initial = await engine.InstallAsync(CreateRuntimeOptions(context, originalDestination));
			var recordPath = initial.InstallRecordPaths.Single();
			var interruptedDestination = Path.Combine(context.Root, "abandoned-parent", "runtime");
			var transactionId = Guid.NewGuid().ToString("N");
			var stagePath = Path.Combine(Path.GetDirectoryName(interruptedDestination)!, $".runtime.veroscript-stage-{transactionId}");
			var backupPath = Path.Combine(Path.GetDirectoryName(originalDestination)!, $".runtime.veroscript-backup-{transactionId}");
			var interrupted = await InstallerTransaction.BeginAsync(transactionId, "install", [new InstallerTransactionComponent(interruptedDestination, originalDestination, stagePath, backupPath, OriginalExisted: true)], CancellationToken.None);
			interrupted.CreateStage(stagePath, CancellationToken.None);
			await WriteAsync(Path.Combine(stagePath, "interrupted.txt"), "new");
			Directory.Move(originalDestination, backupPath);
			await interrupted.SealStageAsync(stagePath, CancellationToken.None);
			Directory.Move(stagePath, interruptedDestination);
			await interrupted.DisposeAsync();
			await engine.RecoverInstallationAsync(await engine.ProbeInstallationAsync(recordPath));
			var finalDestination = Path.Combine(context.Root, "final-parent", "runtime");
			var relocated = await engine.InstallAsync(new InstallOptions { ManifestPath = context.ManifestPath, PayloadRoot = context.Bundle, SelectedComponents = new HashSet<string> { InstallerConstants.RuntimeComponentId }, ComponentDestinations = new Dictionary<string, string> { [InstallerConstants.RuntimeComponentId] = finalDestination, }, ExistingInstallRecordPath = recordPath, });
			Expect(relocated.InstallRecordPaths.Single() == Path.Combine(finalDestination, InstallerConstants.InstallRecordFileName), "Relocation did not complete after recovering from the old record root.");
			Expect(File.Exists(Path.Combine(finalDestination, ToolName("veroscript"))), "Recovered relocation did not install the runtime at its final destination.");
			Expect(!Directory.Exists(originalDestination) && !Directory.Exists(interruptedDestination), "Recovered relocation retained an old or abandoned live directory.");
			Expect(!Directory.Exists(backupPath) && !Directory.Exists(stagePath), "Recovered relocation retained transaction artifacts.");
		});
	}

	private static async Task MaintenanceRequiresExplicitRecoveryAsync()
	{
		await WithBundleAsync(async context =>
		{
			var paths = new FakePathIntegration();
			var engine = new InstallerEngine(paths);
			var destination = Path.Combine(context.Root, "record-recovery", "runtime");
			var old = await engine.InstallAsync(CreateRuntimeOptions(context, destination));
			var installed = await engine.InstallAsync(CreateRuntimeOptions(context, destination));
			var recordPath = installed.InstallRecordPaths.Single();
			Expect(old.InstallationId != installed.InstallationId && old.InstallRecordPaths.Single() == recordPath,
				"The fixture must replace an installation at the same marker path.");
			var pending = TransactionFixture(destination, originalExisted: true);
			await using (var interrupted = await InstallerTransaction.BeginAsync(pending.Id, "install", [pending.Component], CancellationToken.None))
			{
				interrupted.CreateStage(pending.Component.StagePath, CancellationToken.None);
				await WriteAsync(Path.Combine(pending.Component.StagePath, "interrupted.txt"), "new");
				await interrupted.SealStageAsync(pending.Component.StagePath, CancellationToken.None);
				await interrupted.RecordRemovedPathIntentAsync(destination, CancellationToken.None);
				Directory.Move(destination, pending.Component.BackupPath);
				Directory.Move(pending.Component.StagePath, destination);
			}
			await ExpectThrowsAsync<IOException>(() => engine.LoadRecordAsync(recordPath), InstallerError.RecoveryRequired);
			await ExpectThrowsAsync<IOException>(() => engine.UninstallAsync(recordPath, expectedInstallationId: old.InstallationId),
				InstallerError.RecoveryRequired);
			await ExpectThrowsAsync<IOException>(() => engine.RepairAsync(recordPath, context.ManifestPath, context.Bundle,
				expectedInstallationId: old.InstallationId), InstallerError.RecoveryRequired);
			Expect(!File.Exists(recordPath) && Directory.Exists(pending.Component.BackupPath)
				&& File.Exists(Path.Combine(destination, "interrupted.txt")) && !paths.Contains(destination),
				"Opening or attempting maintenance recovered another installation.");
			await engine.RecoverInstallationAsync(await engine.ProbeInstallationAsync(recordPath));
			var restored = await engine.LoadRecordAsync(recordPath);
			Expect(restored.InstallationId == installed.InstallationId && paths.Contains(destination),
				"Explicit recovery did not restore the selected transaction.");
			await ExpectThrowsAsync<IOException>(() => engine.RepairAsync(recordPath, context.ManifestPath, context.Bundle,
				expectedInstallationId: old.InstallationId), InstallerError.DestinationConflict);
			Expect((await engine.LoadRecordAsync(recordPath)).InstallationId == installed.InstallationId,
				"Stale repair confirmation modified the replacement installation.");
			var repaired = await engine.RepairAsync(recordPath, context.ManifestPath, context.Bundle,
				expectedInstallationId: installed.InstallationId);
			Expect(repaired.InstallationId != installed.InstallationId && File.Exists(Path.Combine(destination, ToolName("veroscript"))),
				"Repair with a fresh confirmation did not complete.");
		});
	}

	private static (string Id, InstallerTransactionComponent Component) TransactionFixture(string destination, bool originalExisted, string? transactionId = null)
	{
		var id = transactionId ?? Guid.NewGuid().ToString("N");
		var parent = Path.GetDirectoryName(destination)!;
		var leaf = Path.GetFileName(destination);
		return (id, new(destination, destination, Path.Combine(parent, $".{leaf}.veroscript-stage-{id}"),
			Path.Combine(parent, $".{leaf}.veroscript-backup-{id}"), originalExisted));
	}

	private static async Task MaintenanceRejectsLateUserFilesAsync()
	{
		await WithBundleAsync(async context =>
		{
			foreach (var operation in new[] { "update", "repair", "uninstall" })
			{
				var destination = Path.Combine(context.Root, "late-" + operation, "runtime");
				var paths = new FakePathIntegration();
				var engine = new InstallerEngine(paths, new MemoryAssociationRegistry());
				var installed = await engine.InstallAsync(CreateRuntimeOptions(context, destination, addToPath: true));
				var record = installed.InstallRecordPaths.Single();
				var original = await File.ReadAllTextAsync(record);
				var file = Path.Combine(destination, "keep.txt");
				var added = Path.Combine(destination, "added.txt");
				await WriteAsync(file, "before");
				void LateChange()
				{
					var stamp = File.GetLastWriteTimeUtc(file);
					File.WriteAllText(file, "edited");
					File.SetLastWriteTimeUtc(file, stamp);
					if (operation == "update") File.WriteAllText(added, "late addition");
				}
				var progress = new ImmediateProgress(value => { if (value.Stage == "commit") LateChange(); });
				switch (operation)
				{
					case "update":
						{
							var nextBundle = Path.Combine(context.Root, "late-update-v2");
							var nextManifest = await InstallerBundleBuilder.BuildAsync(nextBundle, "2.0.0",
								new Dictionary<string, string> { [InstallerConstants.RuntimeComponentId] = context.RuntimeSource });
							var upgraded = context with { ManifestPath = nextManifest, Bundle = nextBundle };
							await ExpectThrowsAsync<IOException>(() => engine.InstallAsync(
								CreateRuntimeOptions(upgraded, destination), progress), InstallerError.UserFilesChanged);
							break;
						}
					case "repair":
						{
							await ExpectThrowsAsync<IOException>(() => engine.RepairAsync(record, context.ManifestPath,
								context.Bundle, progress), InstallerError.UserFilesChanged);
							break;
						}
					default:
						{
							paths.OnRemove = LateChange;
							await ExpectThrowsAsync<IOException>(() => engine.UninstallAsync(record), InstallerError.UserFilesChanged);
							break;
						}
				}
				Expect(await File.ReadAllTextAsync(record) == original && await File.ReadAllTextAsync(file) == "edited"
					&& paths.Contains(destination) && (operation != "update" || await File.ReadAllTextAsync(added) == "late addition"),
					$"{operation} did not restore the installed generation and its latest user files.");
				Expect((await engine.ProbeInstallationAsync(record)).State == InstallationProbeState.Installed,
					$"{operation} did not settle its rollback.");
			}
		});
	}

	private static Task CleanupRetainsUnmanagedOriginalsAsync() => CheckCommittedBackupAsync(restart: false);

	private static Task RecoverReportsUnmanagedOriginalsAsync() => CheckCommittedBackupAsync(restart: true);

	private static async Task CheckCommittedBackupAsync(bool restart)
	{
		await WithBundleAsync(async context =>
		{
			var destination = Path.Combine(context.Root, "committed-user-files", "runtime");
			var pending = TransactionFixture(destination, originalExisted: true);
			var (stage, backup) = (pending.Component.StagePath, pending.Component.BackupPath);
			var unknown = Path.Combine(backup, "keep.txt");
			await WriteAsync(Path.Combine(destination, InstallerConstants.InstallRecordFileName), "old record");
			await WriteAsync(Path.Combine(destination, "managed.txt"), "old managed payload");
			await WriteAsync(Path.Combine(destination, "keep.txt"), "initial");
			var registry = new MemoryAssociationRegistry();
			await using var transaction = await InstallerTransaction.BeginAsync(pending.Id, "install", [pending.Component], CancellationToken.None);
			transaction.CreateStage(stage, CancellationToken.None);
			await WriteAsync(Path.Combine(stage, "keep.txt"), "initial");
			await transaction.SealStageAsync(stage, CancellationToken.None);
			await transaction.RecordBackupOwnershipAsync(stage, ["managed.txt", InstallerConstants.InstallRecordFileName], CancellationToken.None);
			Directory.Move(destination, backup);
			Directory.Move(stage, destination);
			await transaction.MarkCommittedAsync(CancellationToken.None);
			using (var held = new FileStream(unknown, FileMode.Open, FileAccess.Write, FileShare.ReadWrite))
			{
				if (restart)
				{
					// Leave the committed log on disk and release the installer locks,
					// while another process's old handle can still write the original.
					await transaction.DisposeAsync();
					held.Write("changed through old handle"u8);
					held.Flush();
					var engine = new InstallerEngine(new FakePathIntegration(), registry);
					var selection = await engine.ProbeInstallationAsync(Path.Combine(destination, InstallerConstants.InstallRecordFileName));
					Expect(selection.State == InstallationProbeState.RecoveryRequired, "A committed journal was not discoverable after restart.");
					var paths = await engine.RecoverInstallationAsync(selection);
					Expect(paths.SequenceEqual([backup]), "Recovery did not return the path of the unmanaged original.");
					var retry = await InstallerTransaction.RecoverForRootsAsync([destination],
						new FakePathIntegration(), CancellationToken.None, registry);
					Expect(retry.Count == 0, "Recovery left a committed journal after cleanup.");
				}
				else
				{
					var result = await transaction.FinishCommittedAsync(registry);
					Expect(!result.CleanupPending && result.PreservedBackupPaths.SequenceEqual([backup]),
						"Committed cleanup did not report its retained backup.");
					held.Write("changed through old handle"u8);
				}
			}
			Expect(!File.Exists(Path.Combine(backup, "managed.txt")) && await File.ReadAllTextAsync(unknown) == "changed through old handle"
				&& await File.ReadAllTextAsync(Path.Combine(destination, "keep.txt")) == "initial",
				"Cleanup discarded an unmanaged original still open for writing.");
		});
	}

	private static async Task TransactionRejectsUnownedStageAsync()
	{
		await WithBundleAsync(async context =>
		{
			foreach (var isDirectory in new[] { true, false })
			{
				var paths = new FakePathIntegration();
				var destination = Path.Combine(context.Root, isDirectory ? "unowned-stage-dir" : "unowned-stage-file", "runtime");
				var pending = TransactionFixture(destination, originalExisted: false);
				var stage = pending.Component.StagePath;
				var occupiedFile = isDirectory ? Path.Combine(stage, "keep.txt") : stage;
				var journal = Path.Combine(Path.GetDirectoryName(stage)!, $".veroscript-transaction-{pending.Id}.json");
				string journalText;
				await using (var transaction = await InstallerTransaction.BeginAsync(pending.Id, "install", [pending.Component], CancellationToken.None))
				{
					await transaction.RecordAddedPathIntentAsync(destination, CancellationToken.None);
					await paths.AddToUserPathAsync(destination, CancellationToken.None);
					journalText = await File.ReadAllTextAsync(journal);
					await WriteAsync(occupiedFile, "independent user file");
					ExpectThrows<IOException>(() => transaction.CreateStage(stage, CancellationToken.None));
					await ExpectThrowsAsync<IOException>(() => transaction.SealStageAsync(stage, CancellationToken.None),
						InstallerError.RollbackStageOwnershipUncertain);
				}
				await ExpectThrowsAsync<IOException>(
					() => InstallerTransaction.RecoverForRootsAsync([destination], paths, CancellationToken.None),
					InstallerError.RollbackStageOwnershipUncertain);
				Expect(await File.ReadAllTextAsync(occupiedFile) == "independent user file" && paths.Contains(destination)
					&& await File.ReadAllTextAsync(journal) == journalText
					&& (!isDirectory || Directory.GetFileSystemEntries(stage).Length == 1),
					"Allocation or rollback adopted an unowned stage or changed the prepared transaction.");
			}
		});
	}

	private static async Task CancelledInstallCleansOwnedStageAsync()
	{
		await WithBundleAsync(async context =>
		{
			var destination = Path.Combine(context.Root, "cancel-partial-copy", "runtime");
			var parent = Path.GetDirectoryName(destination)!;
			var paths = new FakePathIntegration();
			var engine = new InstallerEngine(paths, new MemoryAssociationRegistry());
			using var cancelled = new CancellationTokenSource();
			string? stage = null;
			await ExpectThrowsAsync<OperationCanceledException>(() => engine.InstallAsync(
				CreateRuntimeOptions(context, destination), new ImmediateProgress(value =>
				{
					if (value.Stage != "copy") return;
					stage = Directory.GetDirectories(parent, ".runtime.veroscript-stage-*").Single();
					Expect(Directory.GetFiles(stage, ".veroscript-stage-owner-*").Length == 1,
						"The copy step started without stage ownership.");
					cancelled.Cancel();
				}), cancelled.Token));
			Expect(stage is not null && !Directory.Exists(stage) && !Directory.Exists(destination)
				&& !Directory.EnumerateFiles(parent, ".veroscript-transaction-*.json").Any(),
				"Cancellation left a partially copied stage or a recovery journal.");
		});
	}

	private static async Task TransactionRollbackPreservesUnownedDestinationsAsync()
	{
		await WithBundleAsync(async context =>
		{
			var paths = new FakePathIntegration();
			foreach (var state in new[] { "before-stage", "before-move", "moved", "legacy-moved" })
			{
				var destination = Path.Combine(context.Root, state, "runtime");
				var pending = TransactionFixture(destination, originalExisted: false);
				await using (var transaction = await InstallerTransaction.BeginAsync(pending.Id, "install", [pending.Component], CancellationToken.None))
				{
					if (state != "before-stage")
					{
						if (state == "legacy-moved")
							Directory.CreateDirectory(pending.Component.StagePath);
						else
							transaction.CreateStage(pending.Component.StagePath, CancellationToken.None);
						if (state == "moved")
							await WriteAsync(Path.Combine(pending.Component.StagePath, "keep.txt"), "fixture content");
						if (state != "legacy-moved")
							await transaction.SealStageAsync(pending.Component.StagePath, CancellationToken.None);
						if (state is "moved" or "legacy-moved")
							Directory.Move(pending.Component.StagePath, destination);
					}
					Directory.CreateDirectory(destination);
					if (state != "moved")
						await WriteAsync(Path.Combine(destination, "keep.txt"), "fixture content");
				}
				if (state == "legacy-moved")
				{
					var journalPath = Path.Combine(Path.GetDirectoryName(destination)!, $".veroscript-transaction-{pending.Id}.json");
					var legacy = await RewriteAsLegacyJournalAsync(journalPath);
					await ExpectThrowsAsync<InvalidDataException>(() => InstallerTransaction.RecoverForRootsAsync([destination], paths, CancellationToken.None),
						InstallerError.UnsupportedDataSchema);
					Expect(File.Exists(Path.Combine(destination, "keep.txt")) && await File.ReadAllTextAsync(journalPath) == legacy,
						"Recovery destroyed an ambiguous legacy destination or its journal.");
					continue;
				}
				await InstallerTransaction.RecoverForRootsAsync([destination], paths, CancellationToken.None);
				Expect(!Directory.Exists(pending.Component.StagePath), "Recovery left staged transaction files.");
				Expect(File.Exists(Path.Combine(destination, "keep.txt")) == (state != "moved"),
					$"Recovery did not respect destination ownership in {state}.");
				if (state == "moved") await WriteAsync(Path.Combine(destination, "keep.txt"), "later owner");
				await InstallerTransaction.RecoverForRootsAsync([destination], paths, CancellationToken.None);
				Expect(File.Exists(Path.Combine(destination, "keep.txt")), "Repeated recovery removed a later user's files.");
			}
		});
	}

	private static async Task RollbackPreservesPublishedEditsAsync()
	{
		await WithBundleAsync(async context =>
		{
			var engine = new InstallerEngine(new FakePathIntegration());
			foreach (var scenario in new[] { "new-install-added-file", "backup-added-file", "backup-rewritten-file" })
			{
				var originalExisted = scenario != "new-install-added-file";
				var destination = Path.Combine(context.Root, scenario, "runtime");
				var pending = TransactionFixture(destination, originalExisted);
				var generation = Path.Combine(destination, "generation.txt");
				var marker = Path.Combine(destination, InstallerConstants.InstallRecordFileName);
				const string stagedRecord = "installer-created metadata";
				if (originalExisted) await WriteAsync(generation, "previous generation");
				var sharesNameWithBackup = scenario == "backup-added-file";
				if (sharesNameWithBackup) await WriteAsync(Path.Combine(destination, "user-added.txt"), "file from previous generation");
				await using (var transaction = await InstallerTransaction.BeginAsync(pending.Id, "install", [pending.Component], CancellationToken.None))
				{
					transaction.CreateStage(pending.Component.StagePath, CancellationToken.None);
					await WriteAsync(Path.Combine(pending.Component.StagePath, "generation.txt"), "new version");
					await WriteAsync(Path.Combine(pending.Component.StagePath, InstallerConstants.InstallRecordFileName), stagedRecord);
					await transaction.SealStageAsync(pending.Component.StagePath, CancellationToken.None);
					if (originalExisted) Directory.Move(destination, pending.Component.BackupPath);
					Directory.Move(pending.Component.StagePath, destination);
				}

				var rewrite = scenario == "backup-rewritten-file";
				var edited = rewrite ? generation : Path.Combine(destination, "user-added.txt");
				var stagedTime = File.GetLastWriteTimeUtc(generation);
				const string editedContents = "user edit!!";
				await File.WriteAllTextAsync(edited, editedContents);
				if (rewrite) File.SetLastWriteTimeUtc(edited, stagedTime);

				var journal = Path.Combine(Path.GetDirectoryName(destination)!, $".veroscript-transaction-{pending.Id}.json");
				var journalText = await File.ReadAllTextAsync(journal);
				var selection = await engine.ProbeInstallationAsync(marker);
				for (var attempt = 0; attempt < 2; ++attempt)
				{
					await ExpectThrowsAsync<IOException>(() => engine.RecoverInstallationAsync(selection), InstallerError.RollbackContentsChanged);
					Expect(await File.ReadAllTextAsync(edited) == editedContents
						&& await File.ReadAllTextAsync(marker) == stagedRecord && await File.ReadAllTextAsync(journal) == journalText
						&& Directory.Exists(pending.Component.BackupPath) == originalExisted && !Directory.Exists(pending.Component.StagePath),
						"Rollback damaged a published directory containing user changes.");
					if (sharesNameWithBackup)
						Expect(await File.ReadAllTextAsync(Path.Combine(pending.Component.BackupPath, "user-added.txt")) == "file from previous generation",
							"Rollback overwrote a same-name file in the backup.");
				}

				// The user saves the new data and restores the published bytes before retrying.
				var retained = Path.Combine(context.Root, scenario, "saved-user-file.txt");
				File.Move(edited, retained);
				if (rewrite) await File.WriteAllTextAsync(generation, "new version");
				if (sharesNameWithBackup) Directory.Move(destination, pending.Component.StagePath);
				await engine.RecoverInstallationAsync(await engine.ProbeInstallationAsync(marker));
				Expect(!File.Exists(journal) && !Directory.Exists(pending.Component.BackupPath)
					&& !Directory.Exists(pending.Component.StagePath) && await File.ReadAllTextAsync(retained) == editedContents
					&& (originalExisted ? await File.ReadAllTextAsync(generation) == "previous generation" : !Directory.Exists(destination)),
					"Recovery did not roll back the unchanged stage after the user saved the new data.");
				if (sharesNameWithBackup)
					Expect(await File.ReadAllTextAsync(edited) == "file from previous generation",
						"Recovery did not restore the original same-name file from its backup.");
			}
		});
	}

	private static async Task<string> RewriteAsLegacyJournalAsync(string path)
	{
		var journal = System.Text.Json.Nodes.JsonNode.Parse(await File.ReadAllTextAsync(path))!.AsObject();
		journal["SchemaVersion"] = 1;
		var legacy = journal.ToJsonString();
		await File.WriteAllTextAsync(path, legacy);
		return legacy;
	}

	private static Task UnsupportedInstallerDataAsync() => WithBundleAsync(async context =>
	{
		var destination = Path.Combine(context.Root, "format-boundary", "runtime");
		var paths = new FakePathIntegration();
		var engine = new InstallerEngine(paths);
		var options = CreateRuntimeOptions(context, destination, addToPath: true);
		var installed = await engine.InstallAsync(options);
		var marker = installed.InstallRecordPaths.Single();
		var currentRecord = await File.ReadAllTextAsync(marker);
		var userFile = Path.Combine(destination, "keep.vs");
		await WriteAsync(userFile, "user data");
		foreach (var schema in new int?[] { 1, null })
		{
			var record = System.Text.Json.Nodes.JsonNode.Parse(currentRecord)!.AsObject();
			Expect(record["schemaVersion"]!.GetValue<int>() == InstallerConstants.InstallRecordSchemaVersion,
				"The new installation did not write its schema explicitly.");
			if (schema is { } version) record["schemaVersion"] = version;
			else record.Remove("schemaVersion");
			var snapshot = record.ToJsonString();
			await File.WriteAllTextAsync(marker, snapshot);
			Expect((await engine.ProbeInstallationAsync(marker)).State == InstallationProbeState.UnsupportedDataSchema,
				"An old or unversioned installation was offered for maintenance.");
			await ExpectThrowsAsync<InvalidDataException>(() => engine.InstallAsync(options), InstallerError.UnsupportedDataSchema);
			await ExpectThrowsAsync<InvalidDataException>(() => engine.RepairAsync(marker, context.ManifestPath, context.Bundle),
				InstallerError.UnsupportedDataSchema);
			await ExpectThrowsAsync<InvalidDataException>(() => engine.UninstallAsync(marker), InstallerError.UnsupportedDataSchema);
			Expect(await File.ReadAllTextAsync(marker) == snapshot && await File.ReadAllTextAsync(userFile) == "user data"
				&& paths.Contains(destination), "Unsupported installation data changed live files or PATH.");
			Expect(!Directory.EnumerateFiles(Path.GetDirectoryName(destination)!, ".veroscript-transaction-*.json").Any(),
				"Unsupported installation data started a transaction.");
		}
		await File.WriteAllTextAsync(marker, currentRecord);
		var pending = TransactionFixture(destination, originalExisted: true);
		await using (await InstallerTransaction.BeginAsync(pending.Id, "install", [pending.Component], CancellationToken.None))
		{
		}
		var journalPath = Path.Combine(Path.GetDirectoryName(destination)!, $".veroscript-transaction-{pending.Id}.json");
		var currentJournal = await File.ReadAllTextAsync(journalPath);
		var selected = await engine.ProbeInstallationAsync(marker);
		Expect(selected.State == InstallationProbeState.RecoveryRequired, "The current journal cannot be selected.");
		foreach (var field in new[] { "SchemaVersion", "StageOwnershipVersion" })
		{
			foreach (var schema in new int?[] { 1, null })
			{
				var journal = System.Text.Json.Nodes.JsonNode.Parse(currentJournal)!.AsObject();
				Expect(journal[field]!.GetValue<int>() == 2, "The new journal did not write both version fields.");
				if (schema is { } version)
				{
					journal[field] = version;
				}
				else
				{
					journal.Remove(field);
				}
				var snapshot = journal.ToJsonString();
				await File.WriteAllTextAsync(journalPath, snapshot);
				Expect((await engine.ProbeInstallationAsync(marker)).State == InstallationProbeState.UnsupportedDataSchema,
					"An old or unversioned journal was offered for recovery.");
				await ExpectThrowsAsync<InvalidDataException>(() => engine.RecoverInstallationAsync(selected), InstallerError.UnsupportedDataSchema);
				await ExpectThrowsAsync<InvalidDataException>(() => engine.InstallAsync(options), InstallerError.UnsupportedDataSchema);
				Expect(await File.ReadAllTextAsync(journalPath) == snapshot && await File.ReadAllTextAsync(marker) == currentRecord
					&& paths.Contains(destination), "Unsupported transaction data changed the journal, installation or PATH.");
			}
		}
		await File.WriteAllTextAsync(journalPath, currentJournal);
		await engine.RecoverInstallationAsync(await engine.ProbeInstallationAsync(marker));
		Expect(!File.Exists(journalPath) && await File.ReadAllTextAsync(userFile) == "user data",
			"The current journal did not recover normally.");
		await engine.UninstallAsync(marker);
		Expect(!File.Exists(marker) && !paths.Contains(destination) && await File.ReadAllTextAsync(userFile) == "user data",
			"Uninstall with the current schema did not preserve user data.");
	});

	private static async Task LegacyRecoveryRetainsAllStagesAsync()
	{
		await WithBundleAsync(async context =>
		{
			var first = TransactionFixture(Path.Combine(context.Root, "legacy-a", "live"), originalExisted: false);
			var second = TransactionFixture(Path.Combine(context.Root, "legacy-b", "live"), originalExisted: false, transactionId: first.Id);
			var paths = new FakePathIntegration();
			await using (var transaction = await InstallerTransaction.BeginAsync(first.Id, "install",
					[first.Component, second.Component], CancellationToken.None))
			{
				await WriteAsync(Path.Combine(first.Component.StagePath, "first.txt"), "first was moved");
				await WriteAsync(Path.Combine(second.Component.StagePath, "second.txt"), "second still staged");
				await transaction.RecordRemovedPathIntentAsync(first.Component.Destination, CancellationToken.None);
				Directory.Move(first.Component.StagePath, first.Component.Destination);
			}
			var snapshots = new Dictionary<string, string>();
			foreach (var component in new[] { first.Component, second.Component })
			{
				var journal = Path.Combine(Path.GetDirectoryName(component.Destination)!, $".veroscript-transaction-{first.Id}.json");
				snapshots.Add(journal, await RewriteAsLegacyJournalAsync(journal));
			}
			var engine = new InstallerEngine(paths);
			var marker = Path.Combine(first.Component.Destination, InstallerConstants.InstallRecordFileName);
			var selected = await engine.ProbeInstallationAsync(marker);
			Expect(selected.State == InstallationProbeState.UnsupportedDataSchema, "An old journal was offered for recovery.");
			for (var attempt = 0; attempt < 2; ++attempt)
			{
				await ExpectThrowsAsync<InvalidDataException>(() => engine.RecoverInstallationAsync(selected), InstallerError.UnsupportedDataSchema);
			}
			Expect(await File.ReadAllTextAsync(Path.Combine(first.Component.Destination, "first.txt")) == "first was moved"
				&& await File.ReadAllTextAsync(Path.Combine(second.Component.StagePath, "second.txt")) == "second still staged"
				&& !Directory.Exists(second.Component.Destination) && !paths.Contains(first.Component.Destination),
				"Ambiguous legacy recovery performed a partial rollback.");
			foreach (var (journal, expected) in snapshots)
				Expect(await File.ReadAllTextAsync(journal) == expected, "Ambiguous recovery rewrote a legacy journal.");
		});
	}

	private static Task LegacyJournalAllowsDisjointSiblingAsync() => WithBundleAsync(async context =>
	{
		var parent = Path.Combine(context.Root, "Runtime");
		var oldRoot = Path.Combine(parent, "0.3.1");
		var newRoot = Path.Combine(parent, "0.4.1");
		var paths = new FakePathIntegration();
		var engine = new InstallerEngine(paths);
		var oldOptions = CreateRuntimeOptions(context, oldRoot, addToPath: true);
		var oldInstall = await engine.InstallAsync(oldOptions);
		var oldMarker = oldInstall.InstallRecordPaths.Single();
		var pending = TransactionFixture(oldRoot, originalExisted: true);
		await using (var transaction = await InstallerTransaction.BeginAsync(pending.Id, "install", [pending.Component], CancellationToken.None))
		{
			transaction.CreateStage(pending.Component.StagePath, CancellationToken.None);
			await WriteAsync(Path.Combine(pending.Component.StagePath, "keep.txt"), "older staged files");
		}
		var journalPath = Path.Combine(parent, $".veroscript-transaction-{pending.Id}.json");
		var journal = await RewriteAsLegacyJournalAsync(journalPath);
		var record = System.Text.Json.Nodes.JsonNode.Parse(await File.ReadAllTextAsync(oldMarker))!.AsObject();
		record["schemaVersion"] = 1;
		var marker = record.ToJsonString();
		await File.WriteAllTextAsync(oldMarker, marker);
		var newMarker = Path.Combine(newRoot, InstallerConstants.InstallRecordFileName);
		var newOptions = CreateRuntimeOptions(context, newRoot, addToPath: true);

		var ambiguous = System.Text.Json.Nodes.JsonNode.Parse(journal)!.AsObject();
		ambiguous["Entries"]![0]!["StagePath"] = Path.Combine(parent, "unknown staging");
		await File.WriteAllTextAsync(journalPath, ambiguous.ToJsonString());
		Expect((await engine.ProbeInstallationAsync(newMarker)).State == InstallationProbeState.UnsupportedDataSchema,
			"The installer ignored a legacy journal without a verifiable directory assignment.");
		await ExpectThrowsAsync<InvalidDataException>(() => engine.InstallAsync(newOptions), InstallerError.UnsupportedDataSchema);
		Expect(!Directory.Exists(newRoot), "An ambiguous legacy journal was ignored during installation.");
		await File.WriteAllTextAsync(journalPath, journal);

		Expect((await engine.ProbeInstallationAsync(oldMarker)).State == InstallationProbeState.UnsupportedDataSchema
			&& (await engine.ProbeInstallationAsync(newMarker)).State == InstallationProbeState.Missing,
			"The current and previous installation locations were not distinguished.");
		await ExpectThrowsAsync<InvalidDataException>(() => engine.InstallAsync(oldOptions), InstallerError.UnsupportedDataSchema);
		await engine.InstallAsync(newOptions);
		await engine.RepairAsync(newMarker, context.ManifestPath, context.Bundle);
		await InstallerTransaction.RecoverForRootsAsync([newRoot], paths, CancellationToken.None);
		await engine.UninstallAsync(newMarker);
		Expect(!File.Exists(newMarker) && !paths.Contains(newRoot) && paths.Contains(oldRoot)
			&& await File.ReadAllTextAsync(oldMarker) == marker
			&& await File.ReadAllTextAsync(journalPath) == journal
			&& await File.ReadAllTextAsync(Path.Combine(pending.Component.StagePath, "keep.txt")) == "older staged files",
			"Maintaining the new sibling changed the old installation, journal or PATH.");
	});

	private static Task WindowsPathTransactionPreservesRawValueAsync()
	{
		if (!OperatingSystem.IsWindows())
		{
			Console.WriteLine("SKIP raw Windows PATH registry fixture: Windows is required.");
			return Task.CompletedTask;
		}
		return VerifyWindowsPathRegistryAsync();
	}

	[System.Runtime.Versioning.SupportedOSPlatform("windows")]
	private static Task VerifyWindowsPathRegistryAsync() => WithBundleAsync(async context =>
	{
		var keyPath = @"Software\VeroScriptInstallerTests-" + Guid.NewGuid().ToString("N");
		using var key = Registry.CurrentUser.CreateSubKey(keyPath);
		try
		{
			var lockPath = Path.Combine(context.Root, "shared", "user-path.lock");
			var adapter = new WindowsPathIntegration(writable => Registry.CurrentUser.OpenSubKey(keyPath, writable), lockPath);
			var secondAdapter = new WindowsPathIntegration(writable => Registry.CurrentUser.OpenSubKey(keyPath, writable), lockPath);
			var engine = new InstallerEngine(adapter, new MemoryAssociationRegistry());
			const string raw = @"  C:\space  ;;%SystemRoot%\System32;";
			var owned = Path.Combine(context.Root, "first-root", "runtime");
			var pathWithOwned = raw + ";" + owned;
			string? Raw() => key.GetValue("Path", null, RegistryValueOptions.DoNotExpandEnvironmentNames) as string;
			void Set(string value, RegistryValueKind kind = RegistryValueKind.ExpandString) => key.SetValue("Path", value, kind);
			void Check(string expected, RegistryValueKind kind = RegistryValueKind.ExpandString) =>
				Expect(Raw() == expected && key.GetValueKind("Path") == kind, "PATH text or RegistryValueKind changed unexpectedly.");

			Set(raw);
			var installed = await engine.InstallAsync(CreateRuntimeOptions(context, owned, addToPath: true));
			Expect(installed.PathAdded, "The new exact PATH entry is not recorded as owned.");
			Check(pathWithOwned);
			await engine.UninstallAsync(installed.InstallRecordPaths.Single(), expectedInstallationId: installed.InstallationId);
			Check(raw);

			var literalAlias = @"%LOCALAPPDATA%\VeroScript Test";
			var absoluteAlias = Environment.ExpandEnvironmentVariables(literalAlias);
			Set(literalAlias);
			Expect(adapter.Prepare(null, absoluteAlias, out _) is null,
				"A user replacement with an environment expression was claimed as owned.");
			Check(literalAlias);
			Set(pathWithOwned, RegistryValueKind.String);
			var first = TransactionFixture(owned, originalExisted: false);
			var other = TransactionFixture(Path.Combine(context.Root, "different-root", "runtime"), originalExisted: false);
			var planned = adapter.Prepare(null, owned, out _)!;
			await using (var transaction = await InstallerTransaction.BeginAsync(first.Id, "uninstall", [first.Component], CancellationToken.None,
				pathIntegration: adapter))
			{
				await ExpectThrowsAsync<InvalidOperationException>(() => InstallerTransaction.BeginAsync(other.Id, "install", [other.Component],
					CancellationToken.None, pathIntegration: secondAdapter), InstallerError.Busy);
				await transaction.ApplyWindowsPathAsync(adapter, planned, CancellationToken.None);
				Check(raw, RegistryValueKind.String);
			}
			await InstallerTransaction.RecoverForRootsAsync([owned], secondAdapter, CancellationToken.None);
			Check(pathWithOwned, RegistryValueKind.String);

			var edited = TransactionFixture(owned, originalExisted: false);
			await using (var transaction = await InstallerTransaction.BeginAsync(edited.Id, "uninstall", [edited.Component], CancellationToken.None,
				pathIntegration: adapter))
			{
				await transaction.ApplyWindowsPathAsync(adapter, planned, CancellationToken.None);
			}
			Set(raw, RegistryValueKind.ExpandString);
			await InstallerTransaction.RecoverForRootsAsync([owned], secondAdapter, CancellationToken.None);
			Check(raw);

			var marker = Path.Combine(owned, InstallerConstants.InstallRecordFileName);
			foreach (var wroteValue in new[] { false, true })
			{
				Set(pathWithOwned, RegistryValueKind.String);
				var pending = TransactionFixture(owned, originalExisted: false);
				await using (var transaction = await InstallerTransaction.BeginAsync(pending.Id, "uninstall", [pending.Component],
						CancellationToken.None, pathIntegration: adapter))
				{
					transaction.CreateStage(pending.Component.StagePath, CancellationToken.None);
					if (wroteValue)
						await transaction.ApplyWindowsPathAsync(adapter, planned, CancellationToken.None);
					else
					{
						// A user removed this entry before the persisted change could apply.
						Set(raw, RegistryValueKind.String);
						await ExpectThrowsAsync<IOException>(() => transaction.ApplyWindowsPathAsync(adapter, planned, CancellationToken.None),
							InstallerError.DestinationConflict);
					}
				}
				var uncertainJournal = Path.Combine(Path.GetDirectoryName(owned)!, $".veroscript-transaction-{pending.Id}.json");
				if (wroteValue)
				{
					// Reproduce a crash after the registry write and before its durable receipt.
					var incomplete = System.Text.Json.Nodes.JsonNode.Parse(await File.ReadAllTextAsync(uncertainJournal))!.AsObject();
					Expect(incomplete.Remove("WindowsPathApplied"), "The fixture did not record the registry write.");
					await File.WriteAllTextAsync(uncertainJournal, incomplete.ToJsonString());
				}
				var uncertainStageFile = Path.Combine(pending.Component.StagePath, "keep.txt");
				await WriteAsync(uncertainStageFile, "uncertain transaction");
				var uncertainJournalText = await File.ReadAllTextAsync(uncertainJournal);
				var selection = await engine.ProbeInstallationAsync(marker);
				await ExpectThrowsAsync<IOException>(() => engine.RecoverInstallationAsync(selection),
					InstallerError.PathRecoveryUncertain);
				Check(raw, RegistryValueKind.String);
				Expect(await File.ReadAllTextAsync(uncertainStageFile) == "uncertain transaction"
					&& await File.ReadAllTextAsync(uncertainJournal) == uncertainJournalText,
					"Ambiguous PATH recovery discarded its evidence.");
				var laterPath = raw + @";C:\user-edited";
				Set(laterPath, RegistryValueKind.String);
				await engine.RecoverInstallationAsync(await engine.ProbeInstallationAsync(marker));
				Check(laterPath, RegistryValueKind.String);
				Expect(!File.Exists(uncertainJournal), "Recovery could not settle after the user changed the PATH.");
			}
			foreach (var scenario in new[] { "no-intent", "interrupted-uninstall", "interrupted-install" })
			{
				Set(raw, RegistryValueKind.String);
				var originalExisted = scenario != "interrupted-install";
				var legacyRoot = Path.Combine(context.Root, scenario, "runtime");
				var legacyMarker = Path.Combine(legacyRoot, InstallerConstants.InstallRecordFileName);
				var legacyTool = Path.Combine(legacyRoot, ToolName("veroscript"));
				string? originalRecord = null;
				string? originalTool = null;
				if (originalExisted)
				{
					var original = await engine.InstallAsync(CreateRuntimeOptions(context, legacyRoot, addToPath: true));
					Expect(original.PathAdded, "The fixture did not record the installed PATH entry.");
					originalRecord = await File.ReadAllTextAsync(legacyMarker);
					originalTool = await File.ReadAllTextAsync(legacyTool);
				}
				var expectedPath = scenario == "interrupted-uninstall" ? raw : raw + ";" + legacyRoot;
				var legacy = TransactionFixture(legacyRoot, originalExisted);
				var staged = Path.Combine(legacy.Component.StagePath, "keep.txt");
				await using (var transaction = await InstallerTransaction.BeginAsync(legacy.Id,
					originalExisted ? "uninstall" : "install", [legacy.Component], CancellationToken.None, pathIntegration: adapter))
				{
					if (scenario != "no-intent") await WriteAsync(staged, "legacy staged file");
					if (scenario == "interrupted-uninstall")
					{
						await transaction.RecordRemovedPathIntentAsync(legacyRoot, CancellationToken.None);
						Set(expectedPath, RegistryValueKind.String);
					}
					else if (scenario == "interrupted-install")
					{
						await transaction.RecordAddedPathIntentAsync(legacyRoot, CancellationToken.None);
						Set(expectedPath, RegistryValueKind.String);
					}
				}
				var journalPath = Path.Combine(Path.GetDirectoryName(legacyRoot)!, $".veroscript-transaction-{legacy.Id}.json");
				var journalText = await RewriteAsLegacyJournalAsync(journalPath);
				var legacySelection = await engine.ProbeInstallationAsync(legacyMarker);
				for (var attempt = 0; attempt < 2; ++attempt)
				{
					await ExpectThrowsAsync<InvalidDataException>(() => engine.RecoverInstallationAsync(legacySelection),
						InstallerError.UnsupportedDataSchema);
					Check(expectedPath, RegistryValueKind.String);
					Expect(await File.ReadAllTextAsync(journalPath) == journalText
						&& (scenario == "no-intent" ? !File.Exists(staged) : await File.ReadAllTextAsync(staged) == "legacy staged file")
						&& !Directory.Exists(legacy.Component.BackupPath),
						"Recovery discarded legacy PATH evidence or modified the staged component.");
					Expect(originalExisted
						? await File.ReadAllTextAsync(legacyMarker) == originalRecord && await File.ReadAllTextAsync(legacyTool) == originalTool
						: !Directory.Exists(legacyRoot), "Recovery changed the live directory before establishing PATH ownership.");
				}
			}
			await VerifyWindowsRollbackCleanupRetryAsync(context, adapter, key);
		}
		finally
		{
			key.Close();
			Registry.CurrentUser.DeleteSubKeyTree(keyPath);
		}
	});

	[System.Runtime.Versioning.SupportedOSPlatform("windows")]
	private static async Task VerifyWindowsRollbackCleanupRetryAsync(BundleContext context, WindowsPathIntegration adapter, RegistryKey key)
	{
		const string raw = @"  C:\unrelated  ;;%SystemRoot%\System32;";
		key.SetValue("Path", raw, RegistryValueKind.ExpandString);
		var registry = new MemoryAssociationRegistry();
		var engine = new InstallerEngine(adapter, registry);
		var destination = Path.Combine(context.Root, "settled-cleanup", "runtime");
		var installed = await engine.InstallAsync(CreateRuntimeOptions(context, destination, addToPath: true));
		Expect(installed.PathAdded, "The rollback cleanup fixture did not own its PATH entry.");
		var marker = installed.InstallRecordPaths.Single();
		var originalRecord = await File.ReadAllTextAsync(marker);
		var originalPath = raw + ";" + destination;
		var change = adapter.Prepare(null, destination, out _)!;
		var pending = TransactionFixture(destination, originalExisted: true);
		var companion = TransactionFixture(Path.Combine(context.Root, "settled-cleanup-z", "other"),
			originalExisted: false, transactionId: pending.Id);
		var stage = pending.Component.StagePath;
		var journal = Path.Combine(Path.GetDirectoryName(destination)!, $".veroscript-transaction-{pending.Id}.json");
		var siblingJournal = Path.Combine(Path.GetDirectoryName(companion.Component.Destination)!, Path.GetFileName(journal));
		var siblingMarker = Path.Combine(companion.Component.Destination, InstallerConstants.InstallRecordFileName);
		string? RawPath() => key.GetValue("Path", null, RegistryValueOptions.DoNotExpandEnvironmentNames) as string;

		string preparedSibling;
		await using (var transaction = await InstallerTransaction.BeginAsync(pending.Id, "uninstall", [pending.Component, companion.Component],
			CancellationToken.None, pathIntegration: adapter))
		{
			transaction.CreateStage(stage, CancellationToken.None);
			transaction.CreateStage(companion.Component.StagePath, CancellationToken.None);
			await WriteAsync(Path.Combine(stage, "first.txt"), "first staged file");
			await WriteAsync(Path.Combine(stage, "second.txt"), "second staged file");
			await WriteAsync(Path.Combine(companion.Component.StagePath, "staged.txt"), "unmoved component");
			await transaction.SealStageAsync(stage, CancellationToken.None);
			await transaction.SealStageAsync(companion.Component.StagePath, CancellationToken.None);
			await transaction.ApplyWindowsPathAsync(adapter, change, CancellationToken.None);
			Expect(RawPath() == raw, "The fixture did not apply the PATH change before rolling back.");
			preparedSibling = await File.ReadAllTextAsync(siblingJournal);
			Directory.Move(destination, pending.Component.BackupPath);
			Directory.Move(stage, destination);
			await transaction.SettleRollbackAsync(adapter, registry);
		}
		var settledJournal = await File.ReadAllTextAsync(journal);
		using var document = System.Text.Json.JsonDocument.Parse(settledJournal);
		Expect(document.RootElement.GetProperty("State").GetString() == "rolledback"
			&& document.RootElement.GetProperty("RollbackCleanupStages").EnumerateArray()
				.Select(index => index.GetInt32()).ToHashSet().SetEquals([0, 1])
			&& !Directory.Exists(pending.Component.BackupPath) && await File.ReadAllTextAsync(marker) == originalRecord
			&& RawPath() == originalPath && key.GetValueKind("Path") == RegistryValueKind.ExpandString,
			"Settlement did not restore the backup and exact raw PATH before authorizing temporary cleanup.");

		// Simulate a process stopping after deleting one file in the settled stage.
		var stageMarker = Path.Combine(stage, $".veroscript-stage-owner-{pending.Id}");
		File.Delete(Path.Combine(stage, "first.txt"));
		await File.WriteAllTextAsync(siblingJournal, preparedSibling);
		var remaining = Path.Combine(stage, "second.txt");
		key.SetValue("Path", raw, RegistryValueKind.ExpandString);
		var selection = await engine.ProbeInstallationAsync(siblingMarker);
		using (File.Open(remaining, FileMode.Open, FileAccess.Read, FileShare.Read))
		{
			await ExpectThrowsAsync<IOException>(() => engine.RecoverInstallationAsync(selection));
			Expect(await File.ReadAllTextAsync(journal) == settledJournal && File.Exists(remaining)
				&& await File.ReadAllTextAsync(stageMarker) == pending.Id && !Directory.Exists(companion.Component.StagePath)
				&& await File.ReadAllTextAsync(siblingJournal) == preparedSibling
				&& await File.ReadAllTextAsync(marker) == originalRecord && RawPath() == raw,
				"A failed cleanup lost its journal, modified the backup generation or retried the PATH rollback.");
		}
		var replacementFile = Path.Combine(companion.Component.StagePath, "keep.txt");
		await WriteAsync(replacementFile, "independently created after cleanup");
		await ExpectThrowsAsync<IOException>(
			() => engine.RecoverInstallationAsync(selection), InstallerError.RollbackStageOwnershipUncertain);
		Expect(await File.ReadAllTextAsync(replacementFile) == "independently created after cleanup"
			&& await File.ReadAllTextAsync(journal) == settledJournal && await File.ReadAllTextAsync(siblingJournal) == preparedSibling
			&& File.Exists(remaining) && await File.ReadAllTextAsync(marker) == originalRecord && RawPath() == raw,
			"Cleanup removed a replacement directory or changed the settled installation.");

		var retained = Path.Combine(context.Root, "retained-replacement");
		Directory.Move(companion.Component.StagePath, retained);
		using (var heldDirectory = OpenDirectoryWithoutDeleteSharing(stage, 0x80000000, 3, IntPtr.Zero, 3, 0x02000000, IntPtr.Zero))
		{
			Expect(!heldDirectory.IsInvalid, "The fixture could not hold the stage directory open.");
			await ExpectThrowsAsync<IOException>(() => engine.RecoverInstallationAsync(selection));
			Expect(await File.ReadAllTextAsync(stageMarker) == pending.Id && await File.ReadAllTextAsync(journal) == settledJournal
				&& await File.ReadAllTextAsync(marker) == originalRecord && RawPath() == raw,
				"An open directory handle caused cleanup to discard its ownership marker or settled journal.");
		}
		await engine.RecoverInstallationAsync(await engine.ProbeInstallationAsync(siblingMarker));
		Expect(!File.Exists(journal) && !File.Exists(siblingJournal) && !Directory.Exists(stage)
			&& !Directory.Exists(companion.Component.StagePath) && await File.ReadAllTextAsync(marker) == originalRecord
			&& await File.ReadAllTextAsync(Path.Combine(retained, "keep.txt")) == "independently created after cleanup"
			&& RawPath() == raw && key.GetValueKind("Path") == RegistryValueKind.ExpandString,
			"Recovery could not finish partial cleanup without replaying the settled PATH rollback.");
	}

	[System.Runtime.InteropServices.DllImport("kernel32.dll", EntryPoint = "CreateFileW", CharSet = System.Runtime.InteropServices.CharSet.Unicode)]
	private static extern Microsoft.Win32.SafeHandles.SafeFileHandle OpenDirectoryWithoutDeleteSharing(string path,
		uint access, uint share, IntPtr security, uint disposition, uint flags, IntPtr template);

	private static async Task RelocationRejectsAnotherComponentsDirectoryAsync()
	{
		await WithBundleAsync(async context =>
		{
			var originalRuntime = Path.Combine(context.Root, "owned-runtime");
			var relocatedRuntime = Path.Combine(context.Root, "relocated-runtime");
			var engine = new InstallerEngine(new FakePathIntegration());
			var installed = await engine.InstallAsync(CreateRuntimeOptions(context, originalRuntime));
			await ExpectThrowsAsync<InvalidOperationException>(() => engine.InstallAsync(new InstallOptions { ManifestPath = context.ManifestPath, PayloadRoot = context.Bundle, SelectedComponents = new HashSet<string>(StringComparer.Ordinal) { InstallerConstants.RuntimeComponentId, InstallerConstants.DocsComponentId, }, ComponentDestinations = new Dictionary<string, string>(StringComparer.Ordinal) { [InstallerConstants.RuntimeComponentId] = relocatedRuntime, [InstallerConstants.DocsComponentId] = originalRuntime, }, ExistingInstallRecordPath = installed.InstallRecordPaths.Single(), }));
			Expect(Directory.Exists(originalRuntime) && !Directory.Exists(relocatedRuntime), "A rejected cross-component relocation changed the existing installation.");
			Expect(File.Exists(Path.Combine(originalRuntime, ToolName("veroscript"))), "A rejected cross-component relocation damaged the runtime.");
			await engine.UninstallAsync(installed.InstallRecordPaths.Single());
		});
	}

	private static async Task TamperedPayloadIsRejectedAsync()
	{
		await WithBundleAsync(async context =>
		{
			await File.AppendAllTextAsync(Path.Combine(context.Bundle, InstallerConstants.PayloadDirectoryName, InstallerConstants.RuntimeComponentId, ToolName("veroscript")), "tampered");
			var destination = Path.Combine(context.Root, "tampered-install");
			await ExpectThrowsAsync<InvalidDataException>(() => new InstallerEngine(new FakePathIntegration()).InstallAsync(CreateRuntimeOptions(context, destination)));
			Expect(!Directory.Exists(destination), "A rejected payload must not create the final destination.");
		});
	}

	private static async Task RepairRestoresFilesAndPathOwnershipAsync()
	{
		await WithBundleAsync(async context =>
		{
			var pathIntegration = new FakePathIntegration();
			var destination = Path.Combine(context.Root, "repair-runtime");
			var engine = new InstallerEngine(pathIntegration);
			var installed = await engine.InstallAsync(new InstallOptions { ManifestPath = context.ManifestPath, PayloadRoot = context.Bundle, SelectedComponents = new HashSet<string> { InstallerConstants.RuntimeComponentId }, ComponentDestinations = new Dictionary<string, string> { [InstallerConstants.RuntimeComponentId] = destination, }, AddToUserPath = true, });
			var executable = Path.Combine(destination, ToolName("veroscript"));
			await File.WriteAllTextAsync(executable, "corrupted");
			var repaired = await engine.RepairAsync(installed.InstallRecordPaths.Single(), context.ManifestPath, context.Bundle);
			Expect(await File.ReadAllTextAsync(executable) == "runtime", "Repair did not restore the original payload.");
			Expect(repaired.PathAdded, "Repair lost ownership of the installer-added PATH entry.");
			await engine.UninstallAsync(repaired.InstallRecordPaths.Single());
			Expect(pathIntegration.RemoveCalls == 1, "Repaired installation did not remove its PATH entry.");
		});
	}

	private static async Task FailedRepairPreservesInstallationAsync()
	{
		await WithBundleAsync(async context =>
		{
			var destination = Path.Combine(context.Root, "repair-preserve-runtime");
			var engine = new InstallerEngine(new FakePathIntegration());
			var installed = await engine.InstallAsync(CreateRuntimeOptions(context, destination));
			var executable = Path.Combine(destination, ToolName("veroscript"));
			await File.AppendAllTextAsync(Path.Combine(context.Bundle, InstallerConstants.PayloadDirectoryName, InstallerConstants.RuntimeComponentId, ToolName("veroscript")), "tampered");
			await ExpectThrowsAsync<InvalidDataException>(() => engine.RepairAsync(installed.InstallRecordPaths.Single(), context.ManifestPath, context.Bundle));
			Expect(await File.ReadAllTextAsync(executable) == "runtime", "A failed repair modified the installed generation.");
			Expect(File.Exists(installed.InstallRecordPaths.Single()), "A failed repair removed the existing install record.");
			await engine.UninstallAsync(installed.InstallRecordPaths.Single());
		});
	}

	private static async Task UnmanagedDestinationIsPreservedAsync()
	{
		await WithBundleAsync(async context =>
		{
			var destination = Path.Combine(context.Root, "user-owned");
			Directory.CreateDirectory(destination);
			var sentinel = Path.Combine(destination, "keep.txt");
			await File.WriteAllTextAsync(sentinel, "keep");
			await ExpectThrowsAsync<IOException>(() => new InstallerEngine(new FakePathIntegration()).InstallAsync(CreateRuntimeOptions(context, destination)), InstallerError.DestinationConflict);
			Expect(await File.ReadAllTextAsync(sentinel) == "keep", "Unmanaged destination content was modified.");
		});
	}

	private static Task UnsafeManifestPathIsRejectedAsync()
	{
		var manifest = CreateMinimalManifest(InstallerConstants.RuntimeComponentId, "runtime", "../escape", false);
		ExpectThrows<InvalidDataException>(() => ManifestValidator.Validate(manifest));
		return Task.CompletedTask;
	}

	private static async Task MissingManifestProductVersionIsRejectedAsync()
	{
		await WithBundleAsync(async context =>
		{
			var valid = await ManifestValidator.LoadAsync(context.ManifestPath);
			Expect(valid.ProductVersion == "1.0.0", "Loading changed the explicit product version.");
			var document = JsonNode.Parse(await File.ReadAllTextAsync(context.ManifestPath))!.AsObject();
			Expect(document.Remove("productVersion"), "The fixture had no product version to remove.");
			await File.WriteAllTextAsync(context.ManifestPath, document.ToJsonString());
			await ExpectThrowsAsync<InvalidDataException>(
				() => ManifestValidator.LoadAsync(context.ManifestPath));
		});
	}

	private static async Task TamperedPathOwnershipIsRejectedAsync()
	{
		await WithBundleAsync(async context =>
		{
			var pathIntegration = new FakePathIntegration();
			var destination = Path.Combine(context.Root, "path-record-runtime");
			var engine = new InstallerEngine(pathIntegration);
			var installed = await engine.InstallAsync(new InstallOptions { ManifestPath = context.ManifestPath, PayloadRoot = context.Bundle, SelectedComponents = new HashSet<string> { InstallerConstants.RuntimeComponentId }, ComponentDestinations = new Dictionary<string, string> { [InstallerConstants.RuntimeComponentId] = destination, }, AddToUserPath = true, });
			var recordPath = installed.InstallRecordPaths.Single();
			var original = await File.ReadAllTextAsync(recordPath);
			var json = JsonNode.Parse(original)?.AsObject() ?? throw new InvalidOperationException("Install record JSON was not an object.");
			json["pathEntry"] = Path.Combine(context.Root, "unrelated-path");
			await File.WriteAllTextAsync(recordPath, json.ToJsonString());
			await ExpectThrowsAsync<InvalidDataException>(() => engine.UninstallAsync(recordPath));
			Expect(pathIntegration.RemoveCalls == 0, "A tampered record removed an unrelated PATH entry.");
			Expect(File.Exists(Path.Combine(destination, ToolName("veroscript"))), "A tampered record modified the installation.");
			await File.WriteAllTextAsync(recordPath, original);
			await engine.UninstallAsync(recordPath);
		});
	}

	private static async Task DestinationCannotOverlapInstallerAsync()
	{
		await WithBundleAsync(async context =>
		{
			var destination = Path.Combine(context.Bundle, "installed-here");
			await ExpectThrowsAsync<InvalidOperationException>(() => new InstallerEngine(new FakePathIntegration()).InstallAsync(CreateRuntimeOptions(context, destination)));
			Expect(!Directory.Exists(destination), "The installer payload was modified by an overlapping destination.");
		});
	}

	private static async Task RegionTaggedLocalizationRequiredAsync()
	{
		var root = Path.Combine(Path.GetTempPath(), $"veroscript-installer-localization-layout-{Guid.NewGuid():N}");
		try
		{
			var runtime = Path.Combine(root, "runtime-source");
			await WriteAsync(Path.Combine(runtime, ToolName("veroscript")), "runtime");
			await WriteAsync(Path.Combine(runtime, ToolName("veroscript-lsp")), "lsp");
			await WriteAsync(Path.Combine(runtime, ToolName("veroscript-dap")), "dap");
			await CreateStandardLibrarySourceAsync(Path.Combine(runtime, "stdlib"));
			await WriteAsync(Path.Combine(runtime, "localization", "shared.json"), "{}");
			await WriteAsync(Path.Combine(runtime, "Vm", VmLibraryName()), "vm library");
			await ExpectThrowsAsync<InvalidDataException>(() => InstallerBundleBuilder.BuildAsync(Path.Combine(root, "bundle"), "1.0.0", new Dictionary<string, string> { [InstallerConstants.RuntimeComponentId] = runtime, }));
		}
		finally
		{
			if (Directory.Exists(root))
			{
				Directory.Delete(root, recursive: true);
			}
		}
	}

	private static async Task CompleteStandardLibraryRequiredAsync()
	{
		var root = Path.Combine(Path.GetTempPath(), $"veroscript-installer-stdlib-layout-{Guid.NewGuid():N}");
		try
		{
			foreach (var missingModule in new[] { "concurrent.vs", "traits.vs", "i18n.vs" })
			{
				var runtime = Path.Combine(root, "runtime-source-" + missingModule);
				await CreateRuntimeSourceAsync(runtime, "runtime");
				File.Delete(Path.Combine(runtime, "stdlib", missingModule));
				InvalidDataException? caught = null;
				try
				{
					await InstallerBundleBuilder.BuildAsync(
						Path.Combine(root, "bundle-" + missingModule), "1.0.0",
						new Dictionary<string, string> { [InstallerConstants.RuntimeComponentId] = runtime, });
				}
				catch (InvalidDataException ex)
				{
					caught = ex;
				}
				if (caught is null)
				{
					throw new InvalidOperationException($"Expected InvalidDataException when missing '{missingModule}'.");
				}
				if (!caught.Message.Contains(missingModule, StringComparison.Ordinal))
				{
					throw new InvalidOperationException($"Expected missing-stdlib diagnostic to name '{missingModule}', got: {caught.Message}");
				}
			}
		}
		finally
		{
			if (Directory.Exists(root))
			{
				Directory.Delete(root, recursive: true);
			}
		}
	}

	private static async Task RuntimeVmRequiredAsync()
	{
		var root = Path.Combine(Path.GetTempPath(), $"veroscript-installer-vm-{Guid.NewGuid():N}");
		try
		{
			var runtime = Path.Combine(root, "runtime");
			await CreateRuntimeSourceAsync(runtime, "runtime");
			Directory.Delete(Path.Combine(runtime, "Vm"), recursive: true);
			await ExpectThrowsAsync<InvalidDataException>(() => InstallerBundleBuilder.BuildAsync(
				Path.Combine(root, "bundle"), "1.0.0", new Dictionary<string, string> { ["runtime"] = runtime }));
		}
		finally
		{
			if (Directory.Exists(root))
			{
				Directory.Delete(root, recursive: true);
			}
		}
	}

	private static async Task BundleRootsCannotOverlapAsync()
	{
		var root = Path.Combine(Path.GetTempPath(), $"veroscript-installer-overlap-{Guid.NewGuid():N}");
		try
		{
			var runtime = Path.Combine(root, "runtime-source");
			await CreateRuntimeSourceAsync(runtime, "runtime");
			await ExpectThrowsAsync<InvalidOperationException>(() => InstallerBundleBuilder.BuildAsync(Path.Combine(runtime, "bundle"), "1.0.0", new Dictionary<string, string> { [InstallerConstants.RuntimeComponentId] = runtime }));
			Expect(!Directory.Exists(Path.Combine(runtime, "bundle")), "An overlapping bundle output was created.");
		}
		finally
		{
			if (Directory.Exists(root))
			{
				Directory.Delete(root, recursive: true);
			}
		}
	}

	private static async Task DowngradeRequiresOptInAsync()
	{
		await WithBundleAsync(async context =>
		{
			var versionTwoBundle = Path.Combine(context.Root, "bundle-v2");
			var versionTwoManifest = await InstallerBundleBuilder.BuildAsync(versionTwoBundle, "2.0.0", new Dictionary<string, string> { [InstallerConstants.RuntimeComponentId] = context.RuntimeSource, });
			var destination = Path.Combine(context.Root, "downgrade-runtime");
			var engine = new InstallerEngine(new FakePathIntegration());
			await engine.InstallAsync(new InstallOptions { ManifestPath = versionTwoManifest, PayloadRoot = versionTwoBundle, SelectedComponents = new HashSet<string> { InstallerConstants.RuntimeComponentId }, ComponentDestinations = new Dictionary<string, string> { [InstallerConstants.RuntimeComponentId] = destination, }, });
			await ExpectThrowsAsync<InvalidOperationException>(() => engine.InstallAsync(CreateRuntimeOptions(context, destination)), InstallerError.Downgrade);
			var record = await engine.LoadRecordAsync(Path.Combine(destination, InstallerConstants.InstallRecordFileName));
			Expect(record.ProductVersion == "2.0.0", "A rejected downgrade changed the installed version.");
			var downgradeOptions = CreateRuntimeOptions(context, destination, allowDowngrade: true);
			var downgraded = await engine.InstallAsync(downgradeOptions);
			Expect(downgraded.ProductVersion == "1.0.0", "Explicit downgrade did not install the requested version.");
			await engine.UninstallAsync(downgraded.InstallRecordPaths.Single());
		});
	}

	private static async Task RepairRequiresExactPackageAsync()
	{
		await WithBundleAsync(async context =>
		{
			var destination = Path.Combine(context.Root, "exact-repair-runtime");
			var engine = new InstallerEngine(new FakePathIntegration());
			var installed = await engine.InstallAsync(CreateRuntimeOptions(context, destination));
			await File.WriteAllTextAsync(Path.Combine(context.RuntimeSource, ToolName("veroscript")), "different-runtime");
			var otherBundle = Path.Combine(context.Root, "other-bundle");
			var otherManifest = await InstallerBundleBuilder.BuildAsync(otherBundle, "1.0.0", new Dictionary<string, string> { [InstallerConstants.RuntimeComponentId] = context.RuntimeSource, });
			await ExpectThrowsAsync<InvalidOperationException>(() => engine.RepairAsync(installed.InstallRecordPaths.Single(), otherManifest, otherBundle), InstallerError.RepairMismatch);
			Expect(await File.ReadAllTextAsync(Path.Combine(destination, ToolName("veroscript"))) == "runtime", "A mismatched repair package changed the installation.");
			await engine.UninstallAsync(installed.InstallRecordPaths.Single());
		});
	}

	private static async Task MultiComponentUpdatesAreAtomicAsync()
	{
		await WithBundleAsync(async context =>
		{
			var runtimeDestination = Path.Combine(context.Root, "atomic-runtime");
			var docsDestination = Path.Combine(context.Root, "atomic-docs");
			var engine = new InstallerEngine(new FakePathIntegration());
			var installed = await engine.InstallAsync(new InstallOptions { ManifestPath = context.ManifestPath, PayloadRoot = context.Bundle, SelectedComponents = new HashSet<string> { InstallerConstants.RuntimeComponentId, InstallerConstants.DocsComponentId, }, ComponentDestinations = new Dictionary<string, string> { [InstallerConstants.RuntimeComponentId] = runtimeDestination, [InstallerConstants.DocsComponentId] = docsDestination, }, });
			await ExpectThrowsAsync<InvalidOperationException>(() => engine.InstallAsync(CreateRuntimeOptions(context, runtimeDestination)));
			Expect(File.Exists(Path.Combine(docsDestination, "reference", "index.md")), "A partial update modified the sibling documentation component.");
			await engine.UninstallAsync(installed.InstallRecordPaths[0]);
		});
	}

	private static Task NullManifestCollectionsAreRejectedAsync()
	{
		var manifest = new InstallerManifest
		{
			ProductVersion = "1.0.0",
			Components = null!
		};
		ExpectThrows<InvalidDataException>(() => ManifestValidator.Validate(manifest));
		return Task.CompletedTask;
	}

	private static async Task UpgradePreservesPathOwnershipAsync()
	{
		await WithBundleAsync(async context =>
		{
			var pathIntegration = new FakePathIntegration();
			var destination = Path.Combine(context.Root, "path-upgrade-runtime");
			var engine = new InstallerEngine(pathIntegration);
			await engine.InstallAsync(new InstallOptions { ManifestPath = context.ManifestPath, PayloadRoot = context.Bundle, SelectedComponents = new HashSet<string> { InstallerConstants.RuntimeComponentId }, ComponentDestinations = new Dictionary<string, string> { [InstallerConstants.RuntimeComponentId] = destination, }, AddToUserPath = true, });
			var upgraded = await engine.InstallAsync(CreateRuntimeOptions(context, destination, addToPath: true));
			Expect(upgraded.PathAdded, "An upgrade lost ownership of its existing PATH entry.");
			await engine.UninstallAsync(upgraded.InstallRecordPaths.Single());
			Expect(pathIntegration.RemoveCalls == 1, "The preserved PATH entry was not removed during uninstall.");
		});
	}

	private static async Task UpgradePreservesUserOwnedFilesAsync()
	{
		await WithBundleAsync(async context =>
		{
			var destination = Path.Combine(context.Root, "user-file-upgrade-runtime");
			var engine = new InstallerEngine(new FakePathIntegration());
			await engine.InstallAsync(CreateRuntimeOptions(context, destination));
			var userFile = Path.Combine(destination, "projects", "hello.vs");
			await WriteAsync(userFile, "void main() {}\n");
			var userEmptyDirectory = Path.Combine(destination, "projects", "empty");
			Directory.CreateDirectory(userEmptyDirectory);
			await File.WriteAllTextAsync(Path.Combine(context.RuntimeSource, ToolName("veroscript")), "runtime-v2");
			var versionTwoBundle = Path.Combine(context.Root, "user-file-bundle-v2");
			var versionTwoManifest = await InstallerBundleBuilder.BuildAsync(versionTwoBundle, "2.0.0", new Dictionary<string, string> { [InstallerConstants.RuntimeComponentId] = context.RuntimeSource, });
			var updated = await engine.InstallAsync(new InstallOptions { ManifestPath = versionTwoManifest, PayloadRoot = versionTwoBundle, SelectedComponents = new HashSet<string> { InstallerConstants.RuntimeComponentId }, ComponentDestinations = new Dictionary<string, string> { [InstallerConstants.RuntimeComponentId] = destination, }, });
			Expect(updated.ProductVersion == "2.0.0", "Update did not record the new version.");
			Expect(await File.ReadAllTextAsync(userFile) == "void main() {}\n", "Update changed a user-owned script.");
			Expect(Directory.Exists(userEmptyDirectory), "Update removed a user-owned empty directory.");
			Expect(await File.ReadAllTextAsync(Path.Combine(destination, ToolName("veroscript"))) == "runtime-v2", "Update did not replace an installer-owned runtime file.");
			await engine.UninstallAsync(updated.InstallRecordPaths.Single());
			Expect(File.Exists(userFile), "Uninstall removed a preserved user-owned script.");
		});
	}

	private static async Task SameVersionUpdateRestoresExecutablePermissionsAsync()
	{
		await WithBundleAsync(async context =>
		{
			var source = Path.Combine(context.Root, "permission-source");
			const string toolName = "CSharpTool.Cli";
			var sourceTool = Path.Combine(source, toolName);
			await WriteAsync(sourceTool, "unchanged apphost bytes");
			var sources = new Dictionary<string, string>
			{
				["core"] = source
			};
			var oldBundle = Path.Combine(context.Root, "permission-old-bundle");
			var oldManifestPath = await InstallerBundleBuilder.BuildAsync(oldBundle, "1.0.0", sources, productDefinition: CreateCustomDefinition());
			var oldManifest = await ManifestValidator.LoadAsync(oldManifestPath);
			var oldFile = oldManifest.Components.Single().Files.Single();
			Expect(!oldFile.Executable, "Old permission fixture unexpectedly marks the apphost executable.");
			var destination = Path.Combine(context.Root, "permission-installed");
			InstallOptions Options(string manifestPath, string bundle, string? record = null) => new()
			{
				ManifestPath = manifestPath,
				PayloadRoot = bundle,
				SelectedComponents = new HashSet<string>
				{
					"core"
				},
				ComponentDestinations = new Dictionary<string, string>
				{
					["core"] = destination
				},
				ExistingInstallRecordPath = record,
			};
			var engine = new InstallerEngine(new FakePathIntegration());
			var installed = await engine.InstallAsync(Options(oldManifestPath, oldBundle));
			var installedTool = Path.Combine(destination, toolName);
			const UnixFileMode executeBits = UnixFileMode.UserExecute | UnixFileMode.GroupExecute | UnixFileMode.OtherExecute;
			if (!OperatingSystem.IsWindows())
			{
				Expect((File.GetUnixFileMode(installedTool) & executeBits) == 0, "Old installation fixture unexpectedly has execution permissions.");
				File.SetUnixFileMode(sourceTool, File.GetUnixFileMode(sourceTool) | executeBits);
			}

			var userFile = Path.Combine(destination, "user-owned.txt");
			await WriteAsync(userFile, "preserve me");
			var newBundle = Path.Combine(context.Root, "permission-new-bundle");
			var newManifestPath = await InstallerBundleBuilder.BuildAsync(newBundle, "1.0.0", sources, productDefinition: CreateCustomDefinition());
			var newManifest = await ManifestValidator.LoadAsync(newManifestPath);
			var newFile = newManifest.Components.Single().Files.Single();
			// Windows has no Unix modes; retain the manifest-only update coverage there.
			if (OperatingSystem.IsWindows())
			{
				newFile.Executable = true;
				File.Delete(newManifestPath);
				await PackageManifestBuilder.WriteAsync(newManifestPath, newManifest);
			}

			Expect(newFile.Executable && newFile.Sha256 == oldFile.Sha256 && newFile.Size == oldFile.Size, "Permission update fixture must retain the same version and file bytes.");
			var updated = await engine.InstallAsync(Options(newManifestPath, newBundle, installed.InstallRecordPaths.Single()));
			Expect(updated.ProductVersion == "1.0.0", "Permission update changed the product version.");
			Expect(await File.ReadAllTextAsync(installedTool) == "unchanged apphost bytes", "Permission update changed the apphost bytes.");
			if (!OperatingSystem.IsWindows())
			{
				Expect((File.GetUnixFileMode(installedTool) & executeBits) == executeBits, "Same-version update did not restore all apphost execution permissions.");
				File.SetUnixFileMode(installedTool, File.GetUnixFileMode(installedTool) & ~executeBits);
			}

			var record = updated.InstallRecordPaths.Single();
			await engine.RepairAsync(record, newManifestPath, newBundle);
			if (!OperatingSystem.IsWindows())
			{
				Expect((File.GetUnixFileMode(installedTool) & executeBits) == executeBits, "Repair did not restore execution permissions when file bytes were unchanged.");
			}

			Expect(await File.ReadAllTextAsync(userFile) == "preserve me", "Update or repair changed a user-owned file.");
			await engine.UninstallAsync(record);
			Expect(!File.Exists(installedTool) && await File.ReadAllTextAsync(userFile) == "preserve me", "Uninstall did not preserve the user file after the permission update.");
		});
	}

	private static async Task UpgradeRejectsUserFileConflictAsync()
	{
		await WithBundleAsync(async context =>
		{
			var destination = Path.Combine(context.Root, "user-file-conflict-runtime");
			var engine = new InstallerEngine(new FakePathIntegration());
			await engine.InstallAsync(CreateRuntimeOptions(context, destination));
			var conflict = Path.Combine(destination, "future-runtime-file.txt");
			await File.WriteAllTextAsync(conflict, "user-owned");
			await WriteAsync(Path.Combine(context.RuntimeSource, "future-runtime-file.txt"), "installer-owned");
			var versionTwoBundle = Path.Combine(context.Root, "conflict-bundle-v2");
			var versionTwoManifest = await InstallerBundleBuilder.BuildAsync(versionTwoBundle, "2.0.0", new Dictionary<string, string> { [InstallerConstants.RuntimeComponentId] = context.RuntimeSource, });
			await ExpectThrowsAsync<IOException>(() => engine.InstallAsync(new InstallOptions { ManifestPath = versionTwoManifest, PayloadRoot = versionTwoBundle, SelectedComponents = new HashSet<string> { InstallerConstants.RuntimeComponentId }, ComponentDestinations = new Dictionary<string, string> { [InstallerConstants.RuntimeComponentId] = destination, }, }));
			Expect(await File.ReadAllTextAsync(conflict) == "user-owned", "A rejected update changed the conflicting user file.");
			Expect(await File.ReadAllTextAsync(Path.Combine(destination, ToolName("veroscript"))) == "runtime", "A rejected update changed the installed runtime generation.");
			await engine.UninstallAsync(Path.Combine(destination, InstallerConstants.InstallRecordFileName));
		});
	}

	private static async Task WindowsCommitRetriesTransientLocksAsync()
	{
		if (!OperatingSystem.IsWindows())
		{
			return;
		}

		var root = Path.Combine(Path.GetTempPath(), $"veroscript-installer-move-{Guid.NewGuid():N}");
		var source = Path.Combine(root, "source");
		var destination = Path.Combine(root, "destination");
		Directory.CreateDirectory(source);
		var lockedFile = Path.Combine(source, "tool.exe");
		await File.WriteAllTextAsync(lockedFile, "locked");
		try
		{
			var stream = new FileStream(lockedFile, FileMode.Open, FileAccess.Read, FileShare.Read);
			var move = FileSystemRetry.MoveDirectoryAsync(source, destination, CancellationToken.None);
			await Task.Delay(300);
			await stream.DisposeAsync();
			await move;
			Expect(Directory.Exists(destination), "A transient executable lock prevented the directory commit.");
			var movedFile = Path.Combine(destination, "tool.exe");
			var deleteStream = new FileStream(movedFile, FileMode.Open, FileAccess.Read, FileShare.Read);
			var delete = FileSystemRetry.DeleteFileAsync(movedFile, CancellationToken.None);
			await Task.Delay(300);
			await deleteStream.DisposeAsync();
			await delete;
			Expect(!File.Exists(movedFile), "A transient executable lock prevented file cleanup.");
		}
		finally
		{
			if (Directory.Exists(root))
			{
				Directory.Delete(root, recursive: true);
			}
		}
	}

	private static async Task UnixPathBlockSupportsMultipleInstallsAsync()
	{
		var root = Path.Combine(Path.GetTempPath(), $"veroscript-installer-profile-{Guid.NewGuid():N}");
		var profile = Path.Combine(root, "profile");
		var first = Path.Combine(root, "runtime-one");
		var second = Path.Combine(root, "runtime-two");
		Directory.CreateDirectory(root);
		try
		{
			var integration = new UnixShellPathIntegration(profile);
			await integration.AddToUserPathAsync(first);
			await integration.AddToUserPathAsync(second);
			var withBoth = await File.ReadAllTextAsync(profile);
			Expect(withBoth.Contains(first, StringComparison.Ordinal) && withBoth.Contains(second, StringComparison.Ordinal), "Adding a second Unix PATH entry replaced the first installation.");
			await integration.RemoveFromUserPathAsync(first);
			var afterRemoval = await File.ReadAllTextAsync(profile);
			Expect(!afterRemoval.Contains(first, StringComparison.Ordinal) && afterRemoval.Contains(second, StringComparison.Ordinal), "Removing one Unix PATH entry removed or retained the wrong installation.");
			var rollbackMutation = await integration.AddToUserPathAsync(first);
			await File.AppendAllTextAsync(profile, Environment.NewLine + "# concurrent user edit" + Environment.NewLine);
			await integration.UndoAsync(rollbackMutation);
			var afterUndo = await File.ReadAllTextAsync(profile);
			Expect(afterUndo.Contains("# concurrent user edit", StringComparison.Ordinal), "PATH rollback overwrote a concurrent shell-profile edit.");
			Expect(!afterUndo.Contains(first, StringComparison.Ordinal) && afterUndo.Contains(second, StringComparison.Ordinal), "PATH rollback removed the wrong managed entry.");
		}
		finally
		{
			if (Directory.Exists(root))
			{
				Directory.Delete(root, recursive: true);
			}
		}
	}

	private static async Task UnixProfileSerializesAcrossDifferentInstallRootsAsync()
	{
		var root = Path.Combine(Path.GetTempPath(), $"veroscript-installer-unix-lock-{Guid.NewGuid():N}");
		var parentA = Path.Combine(root, "parent-a");
		var parentB = Path.Combine(root, "parent-b");
		var profile = Path.Combine(root, "shared-profile");
		Directory.CreateDirectory(parentA);
		Directory.CreateDirectory(parentB);
		try
		{
			await File.WriteAllTextAsync(profile, "# user header\n");
			var integrationA = new UnixShellPathIntegration(profile);
			var integrationB = new UnixShellPathIntegration(profile);

			// Two transactions in different parent install roots targeting the same resolved profile must serialize.
			var txIdA = Guid.NewGuid().ToString("N");
			var txIdB = Guid.NewGuid().ToString("N");
			var compA = new InstallerTransactionComponent(
				Path.Combine(parentA, "app-a"),
				Path.Combine(parentA, "app-a"),
				Path.Combine(parentA, $".app-a.veroscript-stage-{txIdA}"),
				Path.Combine(parentA, $".app-a.veroscript-backup-{txIdA}"),
				OriginalExisted: false,
				RemoveDestinationIfEmpty: false);
			var compB = new InstallerTransactionComponent(
				Path.Combine(parentB, "app-b"),
				Path.Combine(parentB, "app-b"),
				Path.Combine(parentB, $".app-b.veroscript-stage-{txIdB}"),
				Path.Combine(parentB, $".app-b.veroscript-backup-{txIdB}"),
				OriginalExisted: false,
				RemoveDestinationIfEmpty: false);

			await using (var txA = await InstallerTransaction.BeginAsync(
				txIdA, "install", [compA], CancellationToken.None, pathIntegration: integrationA))
			{
				await ExpectThrowsAsync<InvalidOperationException>(
					() => InstallerTransaction.BeginAsync(
						txIdB, "install", [compB], CancellationToken.None, pathIntegration: integrationB),
					InstallerError.Busy);
				await txA.TryRollbackAsync(integrationA, new MemoryAssociationRegistry());
			}

			// Interleaved concurrent add/remove operations through UnixShellPathIntegration must not lose updates.
			var entries = Enumerable.Range(0, 6)
				.Select(i => Path.Combine(root, $"bin-{i}"))
				.ToArray();
			await Task.WhenAll(entries.Select(entry => integrationA.AddToUserPathAsync(entry)));
			await Task.WhenAll(
				integrationB.RemoveFromUserPathAsync(entries[1]),
				integrationA.AddToUserPathAsync(Path.Combine(root, "bin-extra")),
				integrationB.RemoveFromUserPathAsync(entries[3]));
			var finalText = await File.ReadAllTextAsync(profile);
			Expect(finalText.Contains("# user header", StringComparison.Ordinal), "User header was lost during concurrent Unix profile updates.");
			Expect(finalText.Contains(entries[0], StringComparison.Ordinal)
				&& !finalText.Contains(entries[1], StringComparison.Ordinal)
				&& finalText.Contains(entries[2], StringComparison.Ordinal)
				&& !finalText.Contains(entries[3], StringComparison.Ordinal)
				&& finalText.Contains(entries[4], StringComparison.Ordinal)
				&& finalText.Contains(entries[5], StringComparison.Ordinal)
				&& finalText.Contains(Path.Combine(root, "bin-extra"), StringComparison.Ordinal),
				"Interleaved concurrent Unix profile add/remove lost updates.");

			// Symlink alias resolution: if symlinks are allowed, both alias and target share the same real lock path.
			var linkPath = Path.Combine(root, "profile-symlink");
			bool linkCreated = false;
			try
			{
				File.CreateSymbolicLink(linkPath, profile);
				linkCreated = true;
			}
			catch (Exception) when (OperatingSystem.IsWindows())
			{
				Console.WriteLine("SKIP unix-profile symlink alias check: Windows requires symbolic-link permission.");
			}
			if (linkCreated)
			{
				var linkIntegration = new UnixShellPathIntegration(linkPath);
				Expect(string.Equals(
					integrationA.GetProfileLockPath(),
					linkIntegration.GetProfileLockPath(),
					OperatingSystem.IsWindows() ? StringComparison.OrdinalIgnoreCase : StringComparison.Ordinal),
					"Symlink alias and real profile must resolve to the same lock path.");
			}
		}
		finally
		{
			if (Directory.Exists(root))
			{
				Directory.Delete(root, recursive: true);
			}
		}
	}

	private static async Task UnixProfileExternalEditMergeAndCorruptBlockRejectAsync()
	{
		var root = Path.Combine(Path.GetTempPath(), $"veroscript-installer-unix-merge-{Guid.NewGuid():N}");
		var profile = Path.Combine(root, ".bashrc");
		Directory.CreateDirectory(root);
		try
		{
			var existingEntry = Path.Combine(root, "existing-runtime");
			var newEntry = Path.Combine(root, "new-runtime");
			var integration = new UnixShellPathIntegration(profile);
			await File.WriteAllTextAsync(profile, "export FOO=1\n");
			await integration.AddToUserPathAsync(existingEntry);

			// Prepare change, then simulate external user edit BEFORE ApplyChangeUnlockedAsync.
			var plan = await integration.PrepareChangeUnlockedAsync(newEntry, null, null);
			Expect(plan.Change is not null, "Expected UnixPathChange for new entry.");
			await File.AppendAllTextAsync(profile, "export USER_LATE_EDIT=42\n");
			_ = await integration.ApplyChangeUnlockedAsync(plan.Change!);
			var merged = await File.ReadAllTextAsync(profile);
			Expect(merged.Contains("export FOO=1", StringComparison.Ordinal)
				&& merged.Contains("export USER_LATE_EDIT=42", StringComparison.Ordinal)
				&& merged.Contains(existingEntry, StringComparison.Ordinal)
				&& merged.Contains(newEntry, StringComparison.Ordinal),
				"External user edit before commit was not merged cleanly.");

			// Corrupt managed block before ApplyChangeUnlockedAsync must fail explicitly without overwriting.
			var thirdEntry = Path.Combine(root, "third-runtime");
			var plan2 = await integration.PrepareChangeUnlockedAsync(thirdEntry, null, null);
			Expect(plan2.Change is not null, "Expected UnixPathChange for third entry.");
			var corrupted = "export FOO=1\n# >>> VeroScript PATH >>>\nexport PATH='/x':\"$PATH\"\n";
			await File.WriteAllTextAsync(profile, corrupted);
			await ExpectThrowsAsync<InvalidDataException>(() => integration.ApplyChangeUnlockedAsync(plan2.Change!));
			Expect(await File.ReadAllTextAsync(profile) == corrupted, "Corrupted profile was overwritten instead of preserved.");
		}
		finally
		{
			if (Directory.Exists(root))
			{
				Directory.Delete(root, recursive: true);
			}
		}
	}

	private static async Task UnixProfileShellChangeUninstallAndCrashRecoveryAsync()
	{
		var root = Path.Combine(Path.GetTempPath(), $"veroscript-installer-unix-shell-{Guid.NewGuid():N}");
		var fakeHome = Path.Combine(root, "home");
		Directory.CreateDirectory(fakeHome);
		try
		{
			var currentShell = "/bin/bash";
			var integration = new UnixShellPathIntegration(
				profilePathOverride: null,
				shellResolver: () => currentShell,
				homeResolver: () => fakeHome);

			var bashProfile = integration.ResolveRealProfilePath();
			var preExistingEntry = Path.Combine(root, "preexisting-bin");
			var otherInstallEntry = Path.Combine(root, "other-bin");
			var ownedEntry = Path.Combine(root, "owned-bin");

			// Seed bash profile with non-managed content + pre-existing & other entries.
			await File.WriteAllTextAsync(bashProfile, "# keep me\n");
			await integration.AddToUserPathAsync(preExistingEntry);
			await integration.AddToUserPathAsync(otherInstallEntry);

			// 1. Simulate install under bash, then switch $SHELL to zsh, then uninstall using recorded PathProfilePath.
			await WithBundleAsync(async context =>
			{
				var dest = Path.Combine(root, "inst-runtime");
				var engine = new InstallerEngine(integration);
				var installed = await engine.InstallAsync(CreateRuntimeOptions(context, dest, addToPath: true));
				var record = await InstallerJson.ReadInstallationRecordAsync(installed.InstallRecordPaths[0], CancellationToken.None);
				Expect(record.PathAdded && string.Equals(record.PathProfilePath, bashProfile, StringComparison.Ordinal),
					"Install record did not capture resolved Unix target profile path.");
				Expect((await File.ReadAllTextAsync(bashProfile)).Contains(record.PathEntry!, StringComparison.Ordinal),
					"Installed entry missing from bash profile.");

				// Switch shell to zsh BEFORE uninstall!
				currentShell = "/bin/zsh";
				var zshProfile = integration.ResolveRealProfilePath();
				Expect(!string.Equals(zshProfile, bashProfile, StringComparison.Ordinal),
					"Switching SHELL from bash to zsh must resolve a different default profile.");

				await engine.UninstallAsync(installed.InstallRecordPaths[0]);
				var afterUninstall = await File.ReadAllTextAsync(bashProfile);
				Expect(!afterUninstall.Contains(record.PathEntry!, StringComparison.Ordinal),
					"Uninstall after $SHELL change did not remove entry from recorded bash profile.");
				Expect(afterUninstall.Contains(preExistingEntry, StringComparison.Ordinal)
					&& afterUninstall.Contains(otherInstallEntry, StringComparison.Ordinal)
					&& afterUninstall.Contains("# keep me", StringComparison.Ordinal),
					"Uninstall disturbed other entries or non-managed content.");
				Expect(!File.Exists(zshProfile), "Uninstall touched the new $SHELL profile instead of the recorded one.");
			});

			// 2. Crash recovery: interrupted AFTER journal intent BEFORE write, and AFTER write BEFORE Applied=true.
			currentShell = "/bin/bash";
			var preWritePlan = await integration.PrepareChangeUnlockedAsync(ownedEntry, null, bashProfile);
			Expect(preWritePlan.Change is not null && !preWritePlan.Change.AddEntryExistedBefore,
				"Expected unowned new entry plan.");
			// Switch shell before recovery to verify recovery uses recorded TargetProfilePath.
			currentShell = "/bin/zsh";
			// Case A: crashed before writing (Applied == false, file unchanged) -> Undo is idempotent no-op.
			await integration.UndoChangeUnlockedAsync(preWritePlan.Change!);
			await integration.UndoChangeUnlockedAsync(preWritePlan.Change!);
			var afterCaseA = await File.ReadAllTextAsync(bashProfile);
			Expect(!afterCaseA.Contains(ownedEntry, StringComparison.Ordinal)
				&& afterCaseA.Contains(preExistingEntry, StringComparison.Ordinal)
				&& afterCaseA.Contains(otherInstallEntry, StringComparison.Ordinal),
				"Pre-write crash recovery corrupted profile.");

			// Case B: wrote to profile, crashed before recording Applied=true -> Undo removes ownedEntry idempotently.
			_ = await integration.ApplyChangeUnlockedAsync(preWritePlan.Change!);
			Expect((await File.ReadAllTextAsync(bashProfile)).Contains(ownedEntry, StringComparison.Ordinal),
				"ApplyChangeUnlockedAsync did not write ownedEntry.");
			await integration.UndoChangeUnlockedAsync(preWritePlan.Change!);
			await integration.UndoChangeUnlockedAsync(preWritePlan.Change!);
			var afterCaseB = await File.ReadAllTextAsync(bashProfile);
			Expect(!afterCaseB.Contains(ownedEntry, StringComparison.Ordinal)
				&& afterCaseB.Contains(preExistingEntry, StringComparison.Ordinal)
				&& afterCaseB.Contains(otherInstallEntry, StringComparison.Ordinal)
				&& afterCaseB.Contains("# keep me", StringComparison.Ordinal),
				"Post-write crash recovery failed to restore profile cleanly and idempotently.");

			// Case C: pre-existing non-owned entry is NEVER removed by Undo even if mentioned in a change.
			var preExistingChange = new UnixPathChange
			{
				TargetProfilePath = bashProfile,
				AddEntry = preExistingEntry,
				AddEntryExistedBefore = true,
				Applied = true,
			};
			await integration.UndoChangeUnlockedAsync(preExistingChange);
			Expect((await File.ReadAllTextAsync(bashProfile)).Contains(preExistingEntry, StringComparison.Ordinal),
				"Undo removed a pre-existing non-owned PATH entry.");
		}
		finally
		{
			if (Directory.Exists(root))
			{
				Directory.Delete(root, recursive: true);
			}
		}
	}

	private static Task WindowsPathEditPreservesExistingTextAsync()
	{
		var directory = Path.GetFullPath(Path.Combine(Path.GetTempPath(), "VeroScript Path Test"));
		var original = $"  quoted-entry  {Path.PathSeparator}";
		var updated = PathList.Append(original, directory);
		Expect(PathList.Contains(updated, directory), "The appended PATH entry cannot be found.");
		Expect(PathList.RemoveOwnedWindowsEntry(updated, directory) == original, "Adding and removing VeroScript changed unrelated PATH text or empty entries.");
		var duplicate = updated + Path.PathSeparator + directory;
		Expect(PathList.RemoveOwnedWindowsEntry(duplicate, directory) == duplicate, "Removal claimed identical PATH entries.");
		var quoted = (char)34 + directory + (char)34;
		var alias = quoted + Path.PathSeparator + directory;
		Expect(PathList.RemoveOwnedWindowsEntry(alias, directory) == quoted, "Removal deleted a manually quoted PATH alias.");
		return Task.CompletedTask;
	}

	private static InstallOptions CreateRuntimeOptions(BundleContext context, string destination, bool allowDowngrade = false, bool addToPath = false) => new()
	{
		ManifestPath = context.ManifestPath,
		PayloadRoot = context.Bundle,
		SelectedComponents = new HashSet<string>
		{
			InstallerConstants.RuntimeComponentId
		},
		ComponentDestinations = new Dictionary<string, string>
		{
			[InstallerConstants.RuntimeComponentId] = destination,
		},
		AddToUserPath = addToPath,
		AllowDowngrade = allowDowngrade,
	};
	private static InstallerManifest CreateMinimalManifest(string componentId, string payloadDirectory, string filePath, bool executable)
	{
		return new InstallerManifest
		{
			ProductVersion = "1.0.0",
			Components = [new InstallerComponent
			{
				Id = componentId,
				DisplayName = componentId,
				PayloadDirectory = payloadDirectory,
				Files = [new InstallerFile
				{
					Path = filePath,
					Size = 0,
					Sha256 = new string ('0', 64),
					Executable = executable,
				}, ],
			}, ],
		};
	}

	private static async Task WithBundleAsync(Func<BundleContext, Task> action)
	{
		var root = Path.Combine(Path.GetTempPath(), $"veroscript-installer-test-{Guid.NewGuid():N}");
		try
		{
			var runtime = Path.Combine(root, "runtime-source");
			var docs = Path.Combine(root, "docs-source");
			await CreateRuntimeSourceAsync(runtime, "runtime");
			await CreateDocsSourceAsync(docs);
			var bundle = Path.Combine(root, "bundle");
			var manifest = await InstallerBundleBuilder.BuildAsync(bundle, "1.0.0", new Dictionary<string, string> { [InstallerConstants.RuntimeComponentId] = runtime, [InstallerConstants.DocsComponentId] = docs, });
			await action(new BundleContext(root, bundle, manifest, runtime, docs));
		}
		finally
		{
			if (Directory.Exists(root))
			{
				Directory.Delete(root, recursive: true);
			}
		}
	}

	private static async Task CreateRuntimeSourceAsync(string runtime, string executableContents)
	{
		await WriteAsync(Path.Combine(runtime, ToolName("veroscript")), executableContents);
		await WriteAsync(Path.Combine(runtime, ToolName("veroscript-lsp")), "lsp");
		await WriteAsync(Path.Combine(runtime, ToolName("veroscript-dap")), "dap");
		await WriteAsync(Path.Combine(runtime, "Vm", VmLibraryName()), "vm library");
		await CreateStandardLibrarySourceAsync(Path.Combine(runtime, "stdlib"));
		await WriteAsync(Path.Combine(runtime, "localization", "en-US", "shared.json"), "{}");
	}

	private static async Task CreateSdkSourceAsync(string sdk)
	{
		await WriteAsync(Path.Combine(sdk, "include", "Script", "VeroScript.h"), "#pragma once");
		await WriteAsync(Path.Combine(sdk, "include", "Script", "VeroScriptJit.h"), "#pragma once");
		await WriteAsync(Path.Combine(sdk, "include", "Script", "VeroScriptRun.h"), "#pragma once");
		await WriteAsync(Path.Combine(sdk, "include", "Script", "VeroScriptValue.h"), "#pragma once");
		await WriteAsync(Path.Combine(sdk, "include", "Script", "VeroScriptVm.h"), "#pragma once");
		await WriteAsync(Path.Combine(sdk, "lib", LibraryName("VeroScript")), "library");
		await WriteAsync(Path.Combine(sdk, "lib", LibraryName("VeroScriptBytecodeVm")), "vm library");
		await WriteAsync(Path.Combine(sdk, "include", "Vm", "VeroScriptBytecodeVm.h"), "#pragma once");
		await WriteAsync(Path.Combine(sdk, "bin", "Vm", VmLibraryName()), "vm backend");
		await WriteAsync(Path.Combine(sdk, "lib", "cmake", "VeroScriptBytecodeVm", "VeroScriptBytecodeVmConfig.cmake"), "# config");
		await WriteAsync(Path.Combine(sdk, "lib", "cmake", "VeroScriptExecutionContract", "VeroScriptExecutionContractConfig.cmake"), "# config");
		await WriteAsync(Path.Combine(sdk, "lib", "cmake", "VeroScript", "VeroScriptConfig.cmake"), "# config");
		await CreateStandardLibrarySourceAsync(Path.Combine(sdk, "assets", "stdlib"));
	}

	private static async Task CreateStandardLibrarySourceAsync(string directory)
	{
		foreach (var module in StandardLibraryModules)
		{
			await WriteAsync(Path.Combine(directory, module), $"// {module}");
		}
	}

	private static async Task CreateDocsSourceAsync(string docs)
	{
		await WriteAsync(Path.Combine(docs, "reference", "index.md"), "# VeroScript Docs");
	}

	private static async Task WriteAsync(string path, string content)
	{
		Directory.CreateDirectory(Path.GetDirectoryName(path)!);
		await File.WriteAllTextAsync(path, content);
		if (!OperatingSystem.IsWindows() && Path.GetFileName(path).StartsWith("veroscript", StringComparison.OrdinalIgnoreCase))
		{
			File.SetUnixFileMode(path, File.GetUnixFileMode(path) | UnixFileMode.UserExecute);
		}
	}

	private static string ToolName(string stem) => OperatingSystem.IsWindows() ? stem + ".exe" : stem;
	private static string LibraryName(string stem) => OperatingSystem.IsWindows() ? stem + ".lib" : "lib" + stem + ".a";
	private static string VmLibraryName() => OperatingSystem.IsWindows() ? "VeroScriptVmBytecode.dll"
		: OperatingSystem.IsMacOS() ? "libVeroScriptVmBytecode.dylib" : "libVeroScriptVmBytecode.so";
	private static void Expect(bool condition, string message)
	{
		if (!condition)
		{
			throw new InvalidOperationException(message);
		}
	}

	private static void ExpectThrows<T>(Action action)
		where T : Exception
	{
		try
		{
			action();
		}
		catch (T)
		{
			return;
		}

		throw new InvalidOperationException($"Expected {typeof(T).Name}.");
	}

	private static async Task ExceptionAssertionsRejectNoThrowAsync()
	{
		var rejectedSync = false;
		try
		{
			ExpectThrows<InvalidOperationException>(() =>
			{
			});
		}
		catch (InvalidOperationException)
		{
			rejectedSync = true;
		}

		Expect(rejectedSync, "Synchronous exception assertion accepted a successful action.");
		var rejectedAsync = false;
		try
		{
			await ExpectThrowsAsync<InvalidOperationException>(() => Task.CompletedTask);
		}
		catch (InvalidOperationException)
		{
			rejectedAsync = true;
		}

		Expect(rejectedAsync, "Asynchronous exception assertion accepted a successful action.");
	}

	private static async Task ExpectThrowsAsync<T>(Func<Task> action, InstallerError? expectedCode = null)
		where T : Exception
	{
		try
		{
			await action();
		}
		catch (T exception)
		{
			if (expectedCode is not null)
			{
				Expect(InstallerErrors.GetCode(exception) == expectedCode, $"Expected installer error {expectedCode}, got {InstallerErrors.GetCode(exception)}.");
			}

			return;
		}

		throw new InvalidOperationException($"Expected {typeof(T).Name}.");
	}

	private sealed record BundleContext(string Root, string Bundle, string ManifestPath, string RuntimeSource, string DocsSource);
	private sealed class FakePathIntegration : IPathIntegration
	{
		private readonly HashSet<string> _entries = new(OperatingSystem.IsWindows() ? StringComparer.OrdinalIgnoreCase : StringComparer.Ordinal);
		internal int AddCalls { get; private set; }
		internal int RemoveCalls { get; private set; }
		internal int UndoCalls { get; private set; }
		internal string? LastRemoved { get; private set; }
		internal bool ThrowOnRemove { get; set; }
		internal Action? OnRemove { get; set; }

		public Task<bool> ContainsUserPathAsync(string directory, CancellationToken cancellationToken = default)
		{
			cancellationToken.ThrowIfCancellationRequested();
			return Task.FromResult(_entries.Contains(Path.GetFullPath(directory)));
		}

		public Task<PathMutation> AddToUserPathAsync(string directory, CancellationToken cancellationToken = default)
		{
			++AddCalls;
			var fullPath = Path.GetFullPath(directory);
			return Task.FromResult(new PathMutation { Entry = fullPath, Changed = _entries.Add(fullPath) });
		}

		public Task UndoAsync(PathMutation mutation, CancellationToken cancellationToken = default)
		{
			++UndoCalls;
			if (mutation.Changed)
			{
				_entries.Remove(Path.GetFullPath(mutation.Entry));
			}

			return Task.CompletedTask;
		}

		public Task RemoveFromUserPathAsync(string directory, CancellationToken cancellationToken = default)
		{
			++RemoveCalls;
			LastRemoved = Path.GetFullPath(directory);
			if (ThrowOnRemove)
			{
				throw new InvalidOperationException("Injected PATH removal failure.");
			}

			_entries.Remove(LastRemoved);
			OnRemove?.Invoke();
			return Task.CompletedTask;
		}

		internal bool Contains(string directory) => _entries.Contains(Path.GetFullPath(directory));
	}
}
