// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

using System.Security.Cryptography;
using VeroScriptInstaller.Core.Platform;

namespace VeroScriptInstaller.Core;

public sealed class InstallerEngine
{
	private readonly IPathIntegration _pathIntegration;
	private readonly IFileAssociationRegistry _fileAssociations;
	public bool SupportsFileAssociations => _fileAssociations.IsSupported;
	public FileAssociationOptions GetSupportedFileAssociations(InstallerManifest manifest) => SupportsFileAssociations
		? FileAssociationRegistration.SupportedOptions(manifest) : new();

	public InstallerEngine(IPathIntegration? pathIntegration = null, IFileAssociationRegistry? fileAssociations = null)
	{
		_pathIntegration = pathIntegration ?? PathIntegrationFactory.Create();
		_fileAssociations = fileAssociations ?? FileAssociationRegistryFactory.Create();
	}

	public async Task<InstallResult> InstallAsync(
		InstallOptions options,
		IProgress<InstallProgress>? progress = null,
		CancellationToken cancellationToken = default)
	{
		ArgumentNullException.ThrowIfNull(options);
		ArgumentException.ThrowIfNullOrWhiteSpace(options.ManifestPath);
		ArgumentException.ThrowIfNullOrWhiteSpace(options.PayloadRoot);
		ArgumentNullException.ThrowIfNull(options.SelectedComponents);
		ArgumentNullException.ThrowIfNull(options.ComponentDestinations);
		var manifest = await ManifestValidator.LoadAsync(options.ManifestPath, cancellationToken);
		if (options.ExpectedExistingRecord is { } repairRecord
			&& !ManifestValidator.ComputeFingerprint(manifest).Equals(repairRecord.ManifestFingerprint, StringComparison.OrdinalIgnoreCase))
			throw new InvalidOperationException("The repair package changed after verification.")
				.WithInstallerError(InstallerError.RepairMismatch);
		var selected = ResolveSelectedComponents(manifest, options);
		ArgumentNullException.ThrowIfNull(options.FileAssociations);
		if (options.FileAssociations.Any)
		{
			var supported = FileAssociationRegistration.SupportedOptions(manifest);
			if (!_fileAssociations.IsSupported || manifest.Platform != "windows")
			{
				throw new PlatformNotSupportedException("File associations require Windows.");
			}
			if (!selected.Any(item => item.Component.Id == InstallerConstants.RuntimeComponentId)
				|| options.FileAssociations.Source && !supported.Source
				|| options.FileAssociations.Application && !supported.Application
				|| options.FileAssociations.PackageIcon && !supported.PackageIcon)
			{
				throw new InvalidDataException("File associations require the Runtime executable and corresponding installed icons.");
			}
			FileAssociationRegistration.ValidateRuntimeRoot(selected.Single(item => item.Component.Id == InstallerConstants.RuntimeComponentId).Destination);
		}
		foreach (var root in selected.Select(item => item.Destination).Distinct(PathSafety.RelativePathComparer))
		{
			var (state, _) = await InstallerTransaction.ProbeRootAsync(root, cancellationToken);
			if (state == InstallationProbeState.RecoveryRequired) throw InstallerTransaction.RecoveryRequiredException();
			if (state == InstallationProbeState.Busy)
				throw new InvalidOperationException("Another installer is modifying this installation.")
					.WithInstallerError(InstallerError.Busy);
		}
		var pathDefinition = manifest.PathIntegration;
		if (options.PathAlreadyOwned
			&& (pathDefinition is null || selected.All(item => item.Component.Id != pathDefinition.ComponentId)))
		{
			throw new InvalidOperationException("Existing PATH ownership can only be transferred with its configured component.");
		}
		ValidateDestinationRoots(selected.Select(item => item.Destination), options.PayloadRoot);
		var selectedDestinations = selected.ToDictionary(
			item => item.Component.Id, item => item.Destination, StringComparer.Ordinal);
		var existingRecords = new List<InstallationRecord>();
		var existingByComponent = new Dictionary<string, InstallationRecord>(StringComparer.Ordinal);
		InstallationRecord? requestedExistingRecord = null;
		if (!string.IsNullOrWhiteSpace(options.ExistingInstallRecordPath))
		{
			var recordPath = Path.GetFullPath(options.ExistingInstallRecordPath);
			requestedExistingRecord = await LoadRecordAsync(recordPath, cancellationToken);
			EnsureExpectedInstallation(requestedExistingRecord, options.ExpectedExistingInstallationId);
			if (options.ExpectedExistingRecord is { } expected && !RecordsDescribeSameInstallation(requestedExistingRecord, expected))
				throw InstallationChanged();
			if (!requestedExistingRecord.ProductId.Equals(manifest.ProductId, StringComparison.Ordinal))
			{
				throw new InvalidOperationException("The selected installation belongs to a different product.")
					.WithInstallerError(InstallerError.WrongProduct);
			}
			if (!requestedExistingRecord.Platform.Equals(manifest.Platform, StringComparison.Ordinal)
				|| !requestedExistingRecord.Architecture.Equals(manifest.Architecture, StringComparison.Ordinal))
			{
				throw new InvalidOperationException(
					"An existing VeroScript installation cannot be replaced by a package for another platform or architecture.")
					.WithInstallerError(InstallerError.WrongPlatform);
			}
			if (!options.AllowDowngrade
				&& Version.Parse(requestedExistingRecord.ProductVersion)
					.CompareTo(Version.Parse(manifest.ProductVersion)) > 0)
			{
				throw new InvalidOperationException(
					$"Refusing to downgrade the installed product from {requestedExistingRecord.ProductVersion} "
					+ $"to {manifest.ProductVersion}. Use the explicit downgrade option if this is intentional.")
					.WithInstallerError(InstallerError.Downgrade);
			}
			existingRecords.Add(requestedExistingRecord);
			ValidateRelocationRoots(requestedExistingRecord, selectedDestinations);
		}
		foreach (var item in selected)
		{
			InstallationRecord? existing;
			var requestedComponent = requestedExistingRecord?.Components.SingleOrDefault(
				component => component.Id == item.Component.Id);
			if (requestedComponent is not null)
			{
				await ValidateRelocationDestinationAsync(
					requestedComponent.RootPath, item.Destination, cancellationToken);
				existing = requestedExistingRecord;
			}
			else
			{
				existing = await ValidateManagedDestinationAsync(
					item.Destination,
					item.Component.Id,
					manifest.ProductId,
					manifest.ProductVersion,
					manifest.Platform,
					manifest.Architecture,
					options.AllowDowngrade,
					selectedDestinations,
					cancellationToken);
			}
			if (existing is not null && existingRecords.All(record => record.InstallationId != existing.InstallationId))
			{
				existingRecords.Add(existing);
			}
			if (existing is not null)
			{
				existingByComponent[item.Component.Id] = existing;
			}
		}
		if (existingRecords.Select(record => record.InstallationId).Distinct(StringComparer.Ordinal).Count() > 1)
		{
			throw new InvalidOperationException("The selected destinations belong to different VeroScript installations.")
				.WithInstallerError(InstallerError.DestinationConflict);
		}
		var existingPathOwned = existingRecords.Any(record => record.PathAdded);
		if (options.PathAlreadyOwned && !existingPathOwned)
		{
			throw new InvalidOperationException(
				"PATH ownership cannot be transferred without a validated existing installation record.");
		}
		var existingPathEntry = existingRecords
			.Where(record => record.PathAdded)
			.Select(record => record.PathEntry)
			.FirstOrDefault(entry => !string.IsNullOrWhiteSpace(entry));
		var existingPathProfile = existingRecords
			.Where(record => record.PathAdded)
			.Select(record => record.PathProfilePath)
			.FirstOrDefault(profile => !string.IsNullOrWhiteSpace(profile));

		var prepared = new List<PreparedComponent>();
		var preparedRemovals = new List<PreparedComponent>();
		var transactionId = Guid.NewGuid().ToString("N");
		InstallerTransaction? transaction = null;
		var removedComponents = requestedExistingRecord?.Components
			.Where(component => !selectedDestinations.ContainsKey(component.Id)).ToArray() ?? [];
		PathMutation? addedPathMutation = null;
		string? removedPathEntry = null;
		var pathOwned = false;
		string? pathEntry = null;
		string? pathProfilePath = null;
		var installationId = Guid.NewGuid().ToString("D");
		var previousEntry = InstalledApplications.Entry(existingRecords.SingleOrDefault());
		var maintenanceSource = options.MaintenanceSource ?? (previousEntry is null ? null
			: new InstallerMaintenanceSource(InstalledApplications.ExecutablePath(previousEntry.InstallationId), previousEntry.ExecutableSha256));
		PreparedComponent? maintenance = null;
		if (maintenanceSource is not null)
		{
			if (manifest.Platform != "windows" || !_fileAssociations.IsSupported
				|| !InstallerProductCatalog.All.Any(product => product.ProductId == manifest.ProductId))
				throw new InvalidOperationException("Installed Apps registration requires a supported Windows product.");
			var maintenanceDirectory = InstalledApplications.DirectoryPath(installationId);
			ValidateDestinationRoots(selectedDestinations.Values.Append(maintenanceDirectory), options.PayloadRoot);
			PathSafety.EnsureUnlinkedAncestors(maintenanceDirectory);
			if (Directory.Exists(maintenanceDirectory) || File.Exists(maintenanceDirectory))
				throw new IOException("The installation maintenance directory already exists.");
			maintenance = CreatePreparedComponent(new InstallerComponent { Id = "maintenance" },
				maintenanceDirectory, null, transactionId);
		}
		var totalFiles = selected.Sum(item => item.Files.Count);
		var completedFiles = 0;
		try
		{
			foreach (var item in selected)
			{
				var existingComponent = existingByComponent.TryGetValue(item.Component.Id, out var existingRecord)
					? existingRecord.Components.Single(component => component.Id == item.Component.Id)
					: null;
				prepared.Add(CreatePreparedComponent(
					item.Component, item.Destination, existingComponent?.RootPath, transactionId));
			}
			foreach (var removed in removedComponents)
			{
				preparedRemovals.Add(CreatePreparedComponent(
					new InstallerComponent { Id = removed.Id }, removed.RootPath, removed.RootPath, transactionId));
			}

			transaction = await InstallerTransaction.BeginAsync(
				transactionId,
				"install",
				prepared.Select(component => ToTransactionComponent(component, removeIfEmpty: false))
					.Concat(preparedRemovals.Select(component => ToTransactionComponent(component, removeIfEmpty: true)))
					.Concat(maintenance is null ? [] : [ToTransactionComponent(maintenance, removeIfEmpty: false)])
					.ToArray(),
				cancellationToken, async () =>
				{
					foreach (var existing in existingRecords)
					{
						var marker = Path.Combine(existing.Components[0].RootPath, InstallerConstants.InstallRecordFileName);
						await RevalidateSelectedInstallationAsync(marker, existing, cancellationToken);
					}
					foreach (var component in maintenance is null ? prepared : prepared.Append(maintenance))
					{
						PathSafety.EnsureUnlinkedAncestors(component.Destination);
						if (File.Exists(component.Destination)
							|| (!existingByComponent.ContainsKey(component.Component.Id) || !PathsEqual(component.OriginalDestination, component.Destination))
								&& Directory.Exists(component.Destination) && Directory.EnumerateFileSystemEntries(component.Destination).Any())
						{
							throw new IOException("The selected installation destination changed.")
								.WithInstallerError(InstallerError.DestinationConflict);
						}
					}
				}, options.AddToUserPath || existingPathEntry is not null ? _pathIntegration : null,
				existingPathProfile);

			for (var index = 0; index < selected.Count; ++index)
			{
				cancellationToken.ThrowIfCancellationRequested();
				var item = selected[index];
				var preparedComponent = prepared[index];
				var existingComponent = existingByComponent.TryGetValue(item.Component.Id, out var existingRecord)
					? existingRecord.Components.Single(component => component.Id == item.Component.Id)
					: null;
				transaction.CreateStage(preparedComponent.StagePath, cancellationToken);
				var componentPayloadRoot = PathSafety.ResolveUnderRoot(options.PayloadRoot, item.Component.PayloadDirectory);
				PathSafety.EnsureDirectoryIsNotLink(componentPayloadRoot);

				foreach (var file in item.Files)
				{
					cancellationToken.ThrowIfCancellationRequested();
					await CopyAndVerifyFileAsync(componentPayloadRoot, preparedComponent.StagePath, file, cancellationToken);
					++completedFiles;
					progress?.Report(new InstallProgress
					{
						Stage = "copy",
						ComponentId = item.Component.Id,
						RelativePath = file.Path,
						CompletedFiles = completedFiles,
						TotalFiles = totalFiles,
					});
				}
				if (existingComponent is not null)
				{
					await PreserveUnownedFilesAsync(
						preparedComponent,
						existingComponent,
						item.Files,
						cancellationToken);
				}
			}

			for (var index = 0; index < removedComponents.Length; ++index)
			{
				var removed = removedComponents[index];
				var removal = preparedRemovals[index];
				transaction.CreateStage(removal.StagePath, cancellationToken);
				await PreserveUnownedFilesAsync(
					removal, removed, [], cancellationToken);
			}

			string? configuredPath = null;
			if (options.AddToUserPath)
			{
				if (pathDefinition is null)
					throw new InvalidOperationException("This product does not support PATH integration.");
				var pathComponent = selected.SingleOrDefault(item => item.Component.Id == pathDefinition.ComponentId)
					?? throw new InvalidOperationException("PATH integration requires its configured component to be selected.");
				configuredPath = pathDefinition.RelativeDirectory == "."
					? pathComponent.Destination
					: PathSafety.ResolveUnderRoot(pathComponent.Destination, pathDefinition.RelativeDirectory);
			}

			if (OperatingSystem.IsWindows() && _pathIntegration is WindowsPathIntegration windowsPath)
			{
				if (configuredPath is not null || existingPathEntry is not null)
				{
					var change = windowsPath.Prepare(configuredPath, existingPathEntry, out pathEntry);
					if (change is not null) await transaction.ApplyWindowsPathAsync(windowsPath, change, cancellationToken);
					pathOwned = pathEntry is not null;
				}
			}
			else if (_pathIntegration is UnixShellPathIntegration unixPath)
			{
				if (configuredPath is not null || existingPathEntry is not null)
				{
					var targetProfileHint = configuredPath is null
						? existingPathProfile
						: (existingPathEntry is not null && existingPathProfile is not null && PathsEqual(configuredPath, existingPathEntry)
							? existingPathProfile
							: null);
					var plan = await unixPath.PrepareChangeUnlockedAsync(
						configuredPath, existingPathEntry, targetProfileHint, cancellationToken);
					if (plan.Change is not null)
					{
						await transaction.ApplyUnixPathAsync(unixPath, plan.Change, cancellationToken);
					}
					pathEntry = plan.OwnedEntry;
					pathOwned = pathEntry is not null;
					pathProfilePath = pathOwned ? plan.TargetProfilePath : null;
				}
			}
			else
			{
				if (configuredPath is not null)
				{
					var pathAlreadyPresent = await _pathIntegration.ContainsUserPathAsync(configuredPath, cancellationToken);
					if (!pathAlreadyPresent)
						await transaction.RecordAddedPathIntentAsync(configuredPath, cancellationToken);
					addedPathMutation = await _pathIntegration.AddToUserPathAsync(configuredPath, cancellationToken);
					pathOwned = addedPathMutation.Changed || existingPathEntry is not null && PathsEqual(existingPathEntry, configuredPath);
					pathEntry = pathOwned ? addedPathMutation.Entry : null;
				}
				if (existingPathEntry is not null && (configuredPath is null || !PathsEqual(existingPathEntry, configuredPath))
					&& await _pathIntegration.ContainsUserPathAsync(existingPathEntry, cancellationToken))
				{
					await transaction.RecordRemovedPathIntentAsync(existingPathEntry, cancellationToken);
					await _pathIntegration.RemoveFromUserPathAsync(existingPathEntry, cancellationToken);
					removedPathEntry = existingPathEntry;
				}
			}

			if (maintenance is not null && maintenanceSource is not null)
			{
				transaction.CreateStage(maintenance.StagePath, cancellationToken);
				await InstalledApplications.StageAsync(maintenanceSource, maintenance.StagePath, cancellationToken);
			}
			var record = CreateRecord(
				manifest,
				installationId,
				selected,
				pathOwned,
				pathEntry,
				pathProfilePath);
			var associationPlan = FileAssociationRegistration.Prepare(_fileAssociations, options.FileAssociations,
				selected.SingleOrDefault(item => item.Component.Id == InstallerConstants.RuntimeComponentId)?.Destination,
				existingRecords.SingleOrDefault()?.FileAssociations);
			record.FileAssociations = associationPlan.Record;
			record.MaintenanceExecutableSha256 = maintenanceSource?.Sha256;
			ValidateRecord(record);
			var registration = InstalledApplications.Prepare(_fileAssociations, previousEntry, InstalledApplications.Entry(record));
			if (registration is not null)
				await transaction.RecordInstalledApplicationIntentAsync(registration, cancellationToken);
			if (associationPlan.Change is { } associationChange)
			{
				await transaction.RecordFileAssociationsIntentAsync(associationChange, cancellationToken);
			}
			foreach (var component in prepared)
			{
				await InstallerJson.WriteAsync(
					Path.Combine(component.StagePath, InstallerConstants.InstallRecordFileName),
					record,
					cancellationToken);
			}

			progress?.Report(new InstallProgress
			{
				Stage = "commit",
				CompletedFiles = completedFiles,
				TotalFiles = totalFiles,
			});
			foreach (var component in prepared)
			{
				await CommitAsync(transaction, component, cancellationToken);
			}
			foreach (var removal in preparedRemovals)
			{
				cancellationToken.ThrowIfCancellationRequested();
				await CommitAsync(transaction, removal, cancellationToken);
			}
			if (associationPlan.Change is { } pendingAssociations)
			{
				// Registry flushes may block. Keep the wizard responsive so cancellation
				// can be observed between individual registration writes.
				await Task.Run(() => FileAssociationRegistration.Apply(_fileAssociations, pendingAssociations, cancellationToken));
				progress?.Report(new InstallProgress { Stage = "associations", CompletedFiles = completedFiles, TotalFiles = totalFiles });
			}
			if (maintenance is not null) await CommitAsync(transaction, maintenance, cancellationToken);
			if (registration is not null) InstalledApplications.Apply(_fileAssociations, registration);
			await VerifyBackupsAsync(prepared.Concat(preparedRemovals), cancellationToken);
			await transaction.MarkCommittedAsync(cancellationToken);
			var cleanup = await transaction.FinishCommittedAsync(_fileAssociations);
			transaction = null;
			return new InstallResult
			{
				InstallationId = record.InstallationId,
				ProductVersion = record.ProductVersion,
				InstallRecordPaths = record.Components
					.Select(component => Path.Combine(component.RootPath, InstallerConstants.InstallRecordFileName))
					.ToArray(),
				PathAdded = record.PathAdded,
				PathEntry = record.PathEntry,
				DefaultApplicationName = FileAssociationRegistration.DefaultApplicationName(record.FileAssociations),
				AssociationSettingsPreserved = associationPlan.PreservedSettings,
				PreservedBackupPaths = cleanup.PreservedBackupPaths,
			};
		}
		catch
		{
			if (transaction is not null)
			{
				await transaction.TryRollbackAsync(_pathIntegration, _fileAssociations);
				await RollbackPathTransitionAsync(addedPathMutation, removedPathEntry);
				transaction = null;
			}
			else
			{
				for (var index = preparedRemovals.Count - 1; index >= 0; --index)
				{
					await RollbackAsync(preparedRemovals[index]);
				}
				for (var index = prepared.Count - 1; index >= 0; --index)
				{
					await RollbackAsync(prepared[index]);
				}
				await RollbackPathTransitionAsync(addedPathMutation, removedPathEntry);
			}
			throw;
		}
		finally
		{
			if (transaction is not null)
			{
				await transaction.DisposeAsync();
			}
		}
	}

	public async Task<InstallationProbe> ProbeInstallationAsync(
		string recordPath, CancellationToken cancellationToken = default)
	{
		var fullPath = Path.GetFullPath(recordPath);
		var root = Path.GetDirectoryName(fullPath) ?? throw new InvalidDataException("An installation record must have a component root.");
		try
		{
			if (!PathSafety.RelativePathComparer.Equals(Path.GetFileName(fullPath), InstallerConstants.InstallRecordFileName))
				return new(fullPath, InstallationProbeState.Invalid);
			PathSafety.EnsureUnlinkedAncestors(fullPath);
			var (state, recovery) = await InstallerTransaction.ProbeRootAsync(root, cancellationToken);
			if (state == InstallationProbeState.Busy)
				return new(fullPath, state) { Recovery = recovery };
			if (state == InstallationProbeState.RecoveryRequired)
			{
				await InstallerJson.CheckRecoveryRecordSchemaAsync(fullPath, cancellationToken);
				return new(fullPath, state) { Recovery = recovery };
			}
			if (!File.Exists(fullPath))
			{
				return new(fullPath, InstallationProbeState.Missing);
			}
			var record = await InstallerJson.ReadInstallationRecordAsync(fullPath, cancellationToken);
			ValidateRecord(record);
			foreach (var component in record.Components)
			{
				if (PathsEqual(root, component.RootPath)) continue;
				(state, recovery) = await InstallerTransaction.ProbeRootAsync(component.RootPath, cancellationToken);
				if (state is not InstallationProbeState.Missing)
					return new(fullPath, state) { Recovery = recovery };
			}
			await ValidateRecordLocationAndSiblingsAsync(fullPath, record, cancellationToken);
			return new(fullPath, InstallationProbeState.Installed, record);
		}
		catch (InvalidDataException error) when (InstallerErrors.GetCode(error) == InstallerError.UnsupportedDataSchema)
		{
			return new(fullPath, InstallationProbeState.UnsupportedDataSchema);
		}
		catch (Exception error) when (error is IOException or InvalidDataException or UnauthorizedAccessException or System.Text.Json.JsonException
			or ArgumentException or NotSupportedException)
		{
			return new(fullPath, InstallationProbeState.Invalid);
		}
	}

	private static async Task RevalidateSelectedInstallationAsync(
		string marker, InstallationRecord expected, CancellationToken cancellationToken)
	{
		var current = await ReadValidatedRecordAsync(marker, cancellationToken);
		if (!RecordsDescribeSameInstallation(current, expected))
		{
			throw InstallationChanged();
		}
	}

	private static async Task<InstallationRecord> ReadValidatedRecordAsync(string fullPath, CancellationToken cancellationToken)
	{
		PathSafety.EnsureUnlinkedAncestors(fullPath);
		var record = await InstallerJson.ReadInstallationRecordAsync(fullPath, cancellationToken);
		ValidateRecord(record);
		await ValidateRecordLocationAndSiblingsAsync(fullPath, record, cancellationToken);
		return record;
	}

	public async Task<InstallationRecord> LoadRecordAsync(
		string recordPath,
		CancellationToken cancellationToken = default)
	{
		var probe = await ProbeInstallationAsync(recordPath, cancellationToken);
		return probe.State switch
		{
			InstallationProbeState.Installed when probe.Record is { } record => record,
			InstallationProbeState.Missing => throw new FileNotFoundException("The installation record is missing.", probe.RecordPath),
			InstallationProbeState.Busy => throw new InvalidOperationException("Another installer is modifying this installation.")
				.WithInstallerError(InstallerError.Busy),
			InstallationProbeState.RecoveryRequired => throw InstallerTransaction.RecoveryRequiredException(),
			InstallationProbeState.UnsupportedDataSchema => throw InstallerErrors.UnsupportedSchema("installation record or transaction journal"),
			_ => throw new InvalidDataException("The VeroScript installation record is invalid."),
		};
	}

	/// <summary>Recovers the selected transaction and returns any backup paths retained by committed cleanup.</summary>
	public Task<IReadOnlyList<string>> RecoverInstallationAsync(InstallationProbe selection, CancellationToken cancellationToken = default)
	{
		if (selection.State == InstallationProbeState.UnsupportedDataSchema)
			throw InstallerErrors.UnsupportedSchema("installation record or transaction journal");
		if (selection is not { State: InstallationProbeState.RecoveryRequired, Recovery: { } recovery })
			throw new InvalidOperationException("Select the interrupted installation before recovering it.");
		return InstallerTransaction.RecoverForRootsAsync([recovery.Root], _pathIntegration, cancellationToken, _fileAssociations, recovery);
	}

	private static IOException InstallationChanged() =>
		new IOException("The selected installation changed. Reopen maintenance and confirm the current record.")
			.WithInstallerError(InstallerError.DestinationConflict);

	private static void EnsureExpectedInstallation(InstallationRecord record, string? expectedId)
	{
		if (expectedId is not null && record.InstallationId != expectedId) throw InstallationChanged();
	}

	public async Task<InstallResult> RepairAsync(
		string recordPath,
		string manifestPath,
		string payloadRoot,
		IProgress<InstallProgress>? progress = null,
		CancellationToken cancellationToken = default, InstallerMaintenanceSource? maintenanceSource = null,
		string? expectedInstallationId = null)
	{
		var fullRecordPath = Path.GetFullPath(recordPath);
		var record = await LoadRecordAsync(fullRecordPath, cancellationToken);
		EnsureExpectedInstallation(record, expectedInstallationId);
		var manifest = await ManifestValidator.LoadAsync(manifestPath, cancellationToken);
		if (manifest.ProductId != record.ProductId || manifest.ProductVersion != record.ProductVersion
			|| manifest.Platform != record.Platform || manifest.Architecture != record.Architecture)
		{
			throw new InvalidOperationException(
				"Repair requires an installer package with the same product version, platform, and architecture.")
				.WithInstallerError(InstallerError.RepairMismatch);
		}
		if (!ManifestValidator.ComputeFingerprint(manifest).Equals(
				record.ManifestFingerprint, StringComparison.OrdinalIgnoreCase))
		{
			throw new InvalidOperationException("Repair requires the exact installer package used for this installation.")
				.WithInstallerError(InstallerError.RepairMismatch);
		}
		var selected = record.Components.Select(component => component.Id).ToHashSet(StringComparer.Ordinal);
		foreach (var componentId in selected)
		{
			if (!manifest.Components.Any(component => component.Id == componentId))
			{
				throw new InvalidOperationException($"The repair package is missing installed component '{componentId}'.")
					.WithInstallerError(InstallerError.RepairMismatch);
			}
		}
		return await InstallAsync(new InstallOptions
		{
			ManifestPath = manifestPath,
			PayloadRoot = payloadRoot,
			SelectedComponents = selected,
			ComponentDestinations = record.Components.ToDictionary(
					component => component.Id, component => component.RootPath, StringComparer.Ordinal),
			AddToUserPath = record.PathAdded,
			PathAlreadyOwned = record.PathAdded,
			ExistingInstallRecordPath = fullRecordPath,
			ExpectedExistingInstallationId = record.InstallationId,
			ExpectedExistingRecord = record,
			MaintenanceSource = maintenanceSource,
			FileAssociations = record.FileAssociations?.Options ?? new(),
		}, progress, cancellationToken);
	}

	public async Task<UninstallResult> UninstallAsync(string recordPath, CancellationToken cancellationToken = default, string? expectedInstallationId = null)
	{
		var fullRecordPath = Path.GetFullPath(recordPath);
		var record = await LoadRecordAsync(fullRecordPath, cancellationToken);
		EnsureExpectedInstallation(record, expectedInstallationId);
		if (record.Platform != PlatformInfo.CurrentPlatform)
			throw new InvalidOperationException("This installation belongs to another platform.").WithInstallerError(InstallerError.WrongPlatform);
		var transactionId = Guid.NewGuid().ToString("N");
		var prepared = new List<PreparedComponent>();
		InstallerTransaction? transaction = null;
		try
		{
			foreach (var component in record.Components)
			{
				prepared.Add(CreatePreparedComponent(
					new InstallerComponent { Id = component.Id },
					component.RootPath,
					component.RootPath,
					transactionId));
			}

			transaction = await InstallerTransaction.BeginAsync(
				transactionId,
				"uninstall",
				prepared.Select(component => ToTransactionComponent(component, removeIfEmpty: true)).ToArray(),
				cancellationToken, () => RevalidateSelectedInstallationAsync(fullRecordPath, record, cancellationToken),
				record.PathAdded ? _pathIntegration : null,
				record.PathProfilePath);
			for (var index = 0; index < record.Components.Count; ++index)
			{
				cancellationToken.ThrowIfCancellationRequested();
				var component = record.Components[index];
				var preparedComponent = prepared[index];
				transaction.CreateStage(preparedComponent.StagePath, cancellationToken);
				await PreserveUnownedFilesAsync(
					preparedComponent,
					component,
					[],
					cancellationToken);
			}
			if (record.PathAdded && !string.IsNullOrWhiteSpace(record.PathEntry))
			{
				if (OperatingSystem.IsWindows() && _pathIntegration is WindowsPathIntegration windowsPath)
				{
					var change = windowsPath.Prepare(null, record.PathEntry, out _);
					if (change is not null) await transaction.ApplyWindowsPathAsync(windowsPath, change, cancellationToken);
				}
				else if (_pathIntegration is UnixShellPathIntegration unixPath)
				{
					var plan = await unixPath.PrepareChangeUnlockedAsync(
						null, record.PathEntry, record.PathProfilePath, cancellationToken);
					if (plan.Change is not null)
					{
						await transaction.ApplyUnixPathAsync(unixPath, plan.Change, cancellationToken);
					}
				}
				else if (await _pathIntegration.ContainsUserPathAsync(record.PathEntry, cancellationToken))
				{
					await transaction.RecordRemovedPathIntentAsync(record.PathEntry, cancellationToken);
					await _pathIntegration.RemoveFromUserPathAsync(record.PathEntry, cancellationToken);
				}
			}
			var registration = InstalledApplications.Prepare(_fileAssociations, InstalledApplications.Entry(record), null);
			if (registration is not null)
				await transaction.RecordInstalledApplicationIntentAsync(registration, cancellationToken);
			var associationPlan = FileAssociationRegistration.Prepare(_fileAssociations, new(), null, record.FileAssociations);
			if (associationPlan.Change is { } associationChange)
			{
				await transaction.RecordFileAssociationsIntentAsync(associationChange, cancellationToken);
			}
			foreach (var component in prepared)
			{
				await CommitAsync(transaction, component, cancellationToken);
			}
			if (associationPlan.Change is { } pendingAssociations)
			{
				await Task.Run(() => FileAssociationRegistration.Apply(_fileAssociations, pendingAssociations, cancellationToken));
			}
			if (registration is not null) InstalledApplications.Apply(_fileAssociations, registration);
			await VerifyBackupsAsync(prepared, cancellationToken);
			await transaction.MarkCommittedAsync(cancellationToken);
			var deferMaintenance = registration?.Previous is { } previous
				&& OperatingSystem.IsWindows()
				&& PathSafety.RelativePathComparer.Equals(Environment.ProcessPath, InstalledApplications.ExecutablePath(previous.InstallationId));
			var result = await transaction.FinishCommittedAsync(_fileAssociations, deferMaintenance);
			transaction = null;
			return result;
		}
		catch
		{
			if (transaction is not null)
			{
				await transaction.TryRollbackAsync(_pathIntegration, _fileAssociations);
				transaction = null;
			}
			else
			{
				for (var index = prepared.Count - 1; index >= 0; --index)
				{
					await RollbackAsync(prepared[index]);
				}
			}
			throw;
		}
		finally
		{
			if (transaction is not null)
			{
				await transaction.DisposeAsync();
			}
		}
	}

	private static List<SelectedComponent> ResolveSelectedComponents(InstallerManifest manifest, InstallOptions options)
	{
		if (options.SelectedComponents.Count == 0)
		{
			throw new InvalidOperationException("Select at least one installer component.");
		}
		foreach (var required in manifest.Components.Where(component => component.Required))
		{
			if (!options.SelectedComponents.Contains(required.Id))
			{
				throw new InvalidOperationException($"Required component '{required.Id}' is not selected.");
			}
		}
		foreach (var selectedId in options.SelectedComponents)
		{
			var selectedComponent = manifest.Components.SingleOrDefault(component => component.Id == selectedId)
				?? throw new InvalidOperationException($"The package does not contain component '{selectedId}'.");
			var missingDependency = selectedComponent.Dependencies.FirstOrDefault(
				dependency => !options.SelectedComponents.Contains(dependency));
			if (missingDependency is not null)
			{
				throw new InvalidOperationException(
					$"Component '{selectedId}' requires component '{missingDependency}'.");
			}
		}

		var result = new List<SelectedComponent>();
		foreach (var componentId in options.SelectedComponents.OrderBy(value => value, StringComparer.Ordinal))
		{
			var component = manifest.Components.SingleOrDefault(candidate => candidate.Id == componentId)
				?? throw new InvalidOperationException($"The package does not contain component '{componentId}'.");
			if (!options.ComponentDestinations.TryGetValue(componentId, out var destination)
				|| string.IsNullOrWhiteSpace(destination))
			{
				throw new InvalidOperationException($"No installation path was provided for component '{componentId}'.");
			}
			var files = component.Files.ToArray();
			result.Add(new SelectedComponent(component, files, Path.GetFullPath(destination)));
		}
		return result;
	}

	private static void ValidateDestinationRoots(IEnumerable<string> roots, string protectedPayloadRoot)
	{
		var values = roots.Select(Path.GetFullPath).ToArray();
		var payloadRoot = Path.GetFullPath(protectedPayloadRoot);
		foreach (var value in values)
		{
			var pathRoot = Path.GetPathRoot(value);
			if (string.IsNullOrEmpty(pathRoot) || PathsEqual(value, pathRoot))
			{
				throw new InvalidOperationException("A filesystem root cannot be used as an installation directory.")
					.WithInstallerError(InstallerError.DestinationConflict);
			}
			if (PathsEqual(value, payloadRoot)
				|| PathSafety.IsWithinRoot(value, payloadRoot)
				|| PathSafety.IsWithinRoot(payloadRoot, value))
			{
				throw new InvalidOperationException("Installation directories must not overlap the installer payload.")
					.WithInstallerError(InstallerError.DestinationConflict);
			}
		}
		for (var left = 0; left < values.Length; ++left)
		{
			for (var right = left + 1; right < values.Length; ++right)
			{
				if (PathsEqual(values[left], values[right])
					|| PathSafety.IsWithinRoot(values[left], values[right])
					|| PathSafety.IsWithinRoot(values[right], values[left]))
				{
					throw new InvalidOperationException("Component installation directories must not overlap.")
						.WithInstallerError(InstallerError.DestinationConflict);
				}
			}
		}
	}

	private static async Task<InstallationRecord?> ValidateManagedDestinationAsync(
		string destination,
		string incomingComponentId,
		string incomingProductId,
		string incomingVersion,
		string incomingPlatform,
		string incomingArchitecture,
		bool allowDowngrade,
		IReadOnlyDictionary<string, string> selectedDestinations,
		CancellationToken cancellationToken)
	{
		if (File.Exists(destination))
		{
			throw new IOException($"The installation destination is an existing file: {destination}")
				.WithInstallerError(InstallerError.DestinationConflict);
		}
		if (!Directory.Exists(destination))
		{
			return null;
		}
		PathSafety.EnsureNotLink(new DirectoryInfo(destination));
		var entries = Directory.EnumerateFileSystemEntries(destination).ToArray();
		if (entries.Length == 0)
		{
			return null;
		}
		var marker = Path.Combine(destination, InstallerConstants.InstallRecordFileName);
		if (!File.Exists(marker))
		{
			throw new IOException($"Refusing to replace a non-empty directory not managed by VeroScript: {destination}")
				.WithInstallerError(InstallerError.DestinationConflict);
		}
		var record = await InstallerJson.ReadInstallationRecordAsync(marker, cancellationToken);
		ValidateRecord(record);
		if (!record.ProductId.Equals(incomingProductId, StringComparison.Ordinal))
		{
			throw new InvalidOperationException(
				$"The destination belongs to a different product ('{record.ProductId}').")
				.WithInstallerError(InstallerError.WrongProduct);
		}
		if (!record.Platform.Equals(incomingPlatform, StringComparison.Ordinal)
			|| !record.Architecture.Equals(incomingArchitecture, StringComparison.Ordinal))
		{
			throw new InvalidOperationException(
				"The destination belongs to a VeroScript installation for another platform or architecture.")
				.WithInstallerError(InstallerError.WrongPlatform);
		}
		var component = record.Components.SingleOrDefault(item => PathsEqual(item.RootPath, destination))
			?? throw new InvalidDataException("The existing install record does not own its directory.");
		if (!component.Id.Equals(incomingComponentId, StringComparison.Ordinal))
		{
			throw new InvalidOperationException(
				$"The destination is owned by component '{component.Id}', not '{incomingComponentId}'.")
				.WithInstallerError(InstallerError.DestinationConflict);
		}
		await ValidateRecordLocationAndSiblingsAsync(marker, record, cancellationToken);
		if (!allowDowngrade
			&& Version.Parse(record.ProductVersion).CompareTo(Version.Parse(incomingVersion)) > 0)
		{
			throw new InvalidOperationException(
				$"Refusing to downgrade the installed product from {record.ProductVersion} to {incomingVersion}. "
				+ "Use the explicit downgrade option if this is intentional.")
				.WithInstallerError(InstallerError.Downgrade);
		}
		foreach (var installedComponent in record.Components)
		{
			if (!selectedDestinations.TryGetValue(installedComponent.Id, out var selectedDestination)
				|| !PathsEqual(installedComponent.RootPath, selectedDestination))
			{
				throw new InvalidOperationException(
					"All components of an existing VeroScript installation must be replaced together.");
			}
		}
		return record;
	}

	private static void ValidateRelocationRoots(
		InstallationRecord existing,
		IReadOnlyDictionary<string, string> selectedDestinations)
	{
		foreach (var selected in selectedDestinations)
		{
			foreach (var installed in existing.Components)
			{
				if (selected.Key == installed.Id)
				{
					continue;
				}
				if (PathsEqual(selected.Value, installed.RootPath)
					|| PathSafety.IsWithinRoot(selected.Value, installed.RootPath)
					|| PathSafety.IsWithinRoot(installed.RootPath, selected.Value))
				{
					throw new InvalidOperationException(
						"A relocated component destination must not overlap another existing component directory.")
						.WithInstallerError(InstallerError.DestinationConflict);
				}
			}
		}
	}

	private static async Task ValidateRelocationDestinationAsync(
		string existingRoot,
		string destination,
		CancellationToken cancellationToken)
	{
		cancellationToken.ThrowIfCancellationRequested();
		var original = Path.GetFullPath(existingRoot);
		var target = Path.GetFullPath(destination);
		if (PathsEqual(original, target))
		{
			return;
		}
		if (PathSafety.IsWithinRoot(original, target) || PathSafety.IsWithinRoot(target, original))
		{
			throw new InvalidOperationException(
				"A relocated component destination must not overlap its existing installation directory.")
				.WithInstallerError(InstallerError.DestinationConflict);
		}
		if (File.Exists(target))
		{
			throw new IOException($"The installation destination is an existing file: {target}")
				.WithInstallerError(InstallerError.DestinationConflict);
		}
		if (!Directory.Exists(target))
		{
			return;
		}
		PathSafety.EnsureNotLink(new DirectoryInfo(target));
		if (Directory.EnumerateFileSystemEntries(target).Any())
		{
			throw new IOException($"Refusing to move VeroScript into a non-empty directory: {target}")
				.WithInstallerError(InstallerError.DestinationConflict);
		}
		await Task.CompletedTask;
	}

	private static async Task PreserveUnownedFilesAsync(
		PreparedComponent component,
		InstalledComponentRecord existingComponent,
		IReadOnlyList<InstallerFile> incomingFiles,
		CancellationToken cancellationToken)
	{
		var existingRoot = existingComponent.RootPath;
		var stageRoot = component.StagePath;
		var snapshot = new UnownedSnapshot(existingComponent.Files);
		component.Unowned = snapshot;
		var incoming = incomingFiles.Select(file => PathSafety.NormalizeRelativePath(file.Path))
			.ToHashSet(PathSafety.RelativePathComparer);

		foreach (var directory in PathSafety.EnumerateDirectoriesWithoutLinks(existingRoot))
		{
			cancellationToken.ThrowIfCancellationRequested();
			var relative = PathSafety.NormalizeRelativePath(Path.GetRelativePath(existingRoot, directory));
			if (snapshot.OwnedDirectories.Contains(relative))
			{
				continue;
			}
			Directory.CreateDirectory(PathSafety.ResolveUnderRoot(stageRoot, relative));
			snapshot.Directories.Add(relative);
		}
		foreach (var source in PathSafety.EnumerateFilesWithoutLinks(existingRoot))
		{
			cancellationToken.ThrowIfCancellationRequested();
			PathSafety.EnsurePathHasNoLinks(existingRoot, source);
			var relative = PathSafety.NormalizeRelativePath(Path.GetRelativePath(existingRoot, source));
			if (snapshot.OwnedFiles.Contains(relative))
			{
				continue;
			}
			if (incoming.Contains(relative))
			{
				throw new IOException(
					$"Update file '{relative}' conflicts with a user-owned file. Move or rename the user file and retry.")
					.WithInstallerError(InstallerError.DestinationConflict);
			}
			var destination = PathSafety.ResolveUnderRoot(stageRoot, relative);
			Directory.CreateDirectory(Path.GetDirectoryName(destination)!);
			await using var input = new FileStream(source, FileMode.Open, FileAccess.Read, FileShare.Read, 64 * 1024,
				FileOptions.Asynchronous | FileOptions.SequentialScan);
			await using (var output = new FileStream(destination, FileMode.CreateNew, FileAccess.Write, FileShare.None, 64 * 1024,
				FileOptions.Asynchronous | FileOptions.WriteThrough))
			{
				await input.CopyToAsync(output, cancellationToken);
				await output.FlushAsync(cancellationToken);
			}
			UnixFileMode? mode = null;
			if (!OperatingSystem.IsWindows())
			{
				mode = File.GetUnixFileMode(source);
				File.SetUnixFileMode(destination, mode.Value);
			}
			snapshot.Files.Add(relative, (await ContentHashAsync(destination, cancellationToken), mode));
		}
	}

	private static async Task<string> ContentHashAsync(string path, CancellationToken cancellationToken)
	{
		await using var file = new FileStream(path, FileMode.Open, FileAccess.Read, FileShare.Read, 64 * 1024,
			FileOptions.Asynchronous | FileOptions.SequentialScan);
		return Convert.ToHexString(await SHA256.HashDataAsync(file, cancellationToken));
	}

	private static async Task VerifyBackupsAsync(IEnumerable<PreparedComponent> components, CancellationToken cancellationToken)
	{
		foreach (var component in components)
			await VerifyBackupAsync(component, cancellationToken);
	}

	private static async Task VerifyBackupAsync(PreparedComponent component, CancellationToken cancellationToken)
	{
		if (component.Unowned is not { } snapshot) return;
		var root = component.BackupPath;
		try
		{
			var directories = PathSafety.EnumerateDirectoriesWithoutLinks(root)
				.Select(path => PathSafety.NormalizeRelativePath(Path.GetRelativePath(root, path)))
				.Where(path => !snapshot.OwnedDirectories.Contains(path));
			if (!snapshot.Directories.SetEquals(directories))
				throw new InvalidDataException("Unmanaged directory inventory changed.");
			var fileCount = 0;
			foreach (var path in PathSafety.EnumerateFilesWithoutLinks(root))
			{
				cancellationToken.ThrowIfCancellationRequested();
				var relative = PathSafety.NormalizeRelativePath(Path.GetRelativePath(root, path));
				if (snapshot.OwnedFiles.Contains(relative)) continue;
				++fileCount;
				if (!snapshot.Files.TryGetValue(relative, out var expected)
					|| await ContentHashAsync(path, cancellationToken) != expected.Hash
					|| !OperatingSystem.IsWindows() && File.GetUnixFileMode(path) != expected.Mode)
					throw new InvalidDataException($"Unmanaged file changed: '{relative}'.");
			}
			if (fileCount != snapshot.Files.Count) throw new InvalidDataException("Unmanaged file inventory changed.");
		}
		catch (Exception error) when (error is IOException or InvalidDataException or UnauthorizedAccessException)
		{
			throw new IOException($"Could not confirm user files in '{component.OriginalDestination}' are unchanged. The prior installation and its files will be kept for recovery.", error)
				.WithInstallerError(InstallerError.UserFilesChanged);
		}
	}

	private static PreparedComponent CreatePreparedComponent(
		InstallerComponent component,
		string destination,
		string? originalDestination,
		string transactionId)
	{
		var parent = Path.GetDirectoryName(destination)
			?? throw new InvalidOperationException($"Installation path has no parent: {destination}");
		PathSafety.EnsureUnlinkedAncestors(destination);
		Directory.CreateDirectory(parent);
		var leaf = Path.GetFileName(destination.TrimEnd(Path.DirectorySeparatorChar, Path.AltDirectorySeparatorChar));
		var original = Path.GetFullPath(originalDestination ?? destination);
		var originalParent = Path.GetDirectoryName(original)
			?? throw new InvalidOperationException($"Existing installation path has no parent: {original}");
		var originalLeaf = Path.GetFileName(
			original.TrimEnd(Path.DirectorySeparatorChar, Path.AltDirectorySeparatorChar));
		return new PreparedComponent(
			component,
			destination,
			original,
			Path.Combine(parent, $".{leaf}.veroscript-stage-{transactionId}"),
			Path.Combine(originalParent, $".{originalLeaf}.veroscript-backup-{transactionId}"),
			Directory.Exists(original));
	}

	private static InstallerTransactionComponent ToTransactionComponent(
		PreparedComponent component,
		bool removeIfEmpty) => new(
		component.Destination,
		component.OriginalDestination,
		component.StagePath,
		component.BackupPath,
		component.OriginalExisted,
		removeIfEmpty);

	private static async Task CopyAndVerifyFileAsync(
		string payloadRoot,
		string stageRoot,
		InstallerFile file,
		CancellationToken cancellationToken)
	{
		var source = PathSafety.ResolveUnderRoot(payloadRoot, file.Path);
		PathSafety.EnsurePathHasNoLinks(payloadRoot, source);
		var sourceInfo = new FileInfo(source);
		if (sourceInfo.Length != file.Size)
		{
			throw new InvalidDataException($"Payload size mismatch: {file.Path}");
		}
		var destination = PathSafety.ResolveUnderRoot(stageRoot, file.Path);
		Directory.CreateDirectory(Path.GetDirectoryName(destination)!);
		await using var input = new FileStream(source, FileMode.Open, FileAccess.Read, FileShare.Read, 64 * 1024,
			FileOptions.Asynchronous | FileOptions.SequentialScan);
		await using var output = new FileStream(destination, FileMode.CreateNew, FileAccess.Write, FileShare.None, 64 * 1024,
			FileOptions.Asynchronous | FileOptions.WriteThrough);
		using var hash = IncrementalHash.CreateHash(HashAlgorithmName.SHA256);
		var buffer = new byte[128 * 1024];
		long copied = 0;
		while (true)
		{
			var read = await input.ReadAsync(buffer, cancellationToken);
			if (read == 0)
			{
				break;
			}
			copied = checked(copied + read);
			if (copied > file.Size)
			{
				throw new InvalidDataException($"Payload changed while being installed: {file.Path}");
			}
			hash.AppendData(buffer.AsSpan(0, read));
			await output.WriteAsync(buffer.AsMemory(0, read), cancellationToken);
		}
		await output.FlushAsync(cancellationToken);
		if (copied != file.Size || !Convert.ToHexString(hash.GetHashAndReset()).Equals(file.Sha256, StringComparison.OrdinalIgnoreCase))
		{
			throw new InvalidDataException($"Payload SHA-256 mismatch: {file.Path}");
		}
		if (file.Executable && !OperatingSystem.IsWindows())
		{
			var mode = File.GetUnixFileMode(destination);
			File.SetUnixFileMode(destination, mode | UnixFileMode.UserExecute | UnixFileMode.GroupExecute | UnixFileMode.OtherExecute);
		}
	}

	private static InstallationRecord CreateRecord(
		InstallerManifest manifest,
		string installationId,
		IReadOnlyList<SelectedComponent> selected,
		bool pathOwned,
		string? pathEntry,
		string? pathProfilePath = null)
	{
		return new InstallationRecord
		{
			SchemaVersion = InstallerConstants.InstallRecordSchemaVersion,
			InstallationId = installationId,
			ProductId = manifest.ProductId,
			ProductName = manifest.ProductName,
			LocalizedNames = new Dictionary<string, string>(manifest.LocalizedNames, StringComparer.OrdinalIgnoreCase),
			ProductVersion = manifest.ProductVersion,
			Platform = manifest.Platform,
			Architecture = manifest.Architecture,
			ManifestFingerprint = ManifestValidator.ComputeFingerprint(manifest),
			InstalledAtUtc = DateTimeOffset.UtcNow,
			PathAdded = pathOwned,
			PathEntry = pathOwned ? pathEntry : null,
			PathComponentId = pathOwned ? manifest.PathIntegration?.ComponentId : null,
			PathProfilePath = pathOwned ? pathProfilePath : null,
			Components = selected.Select(item => new InstalledComponentRecord
			{
				Id = item.Component.Id,
				RootPath = item.Destination,
				Files = item.Files.Select(file => PathSafety.NormalizeRelativePath(file.Path)).ToList(),
			}).ToList(),
		};
	}

	private static async Task CommitAsync(InstallerTransaction transaction, PreparedComponent component, CancellationToken cancellationToken)
	{
		await transaction.SealStageAsync(component.StagePath, cancellationToken);
		if (!PathsEqual(component.OriginalDestination, component.Destination)
			&& Directory.Exists(component.Destination))
		{
			if (Directory.EnumerateFileSystemEntries(component.Destination).Any())
			{
				throw new IOException(
					$"The relocation destination became non-empty: {component.Destination}");
			}
			Directory.Delete(component.Destination);
		}
		if (Directory.Exists(component.OriginalDestination))
		{
			if (!component.OriginalExisted)
				throw new IOException("The installation destination was created after preparation.")
					.WithInstallerError(InstallerError.DestinationConflict);
			if (component.Unowned is { } snapshot)
				await transaction.RecordBackupOwnershipAsync(component.StagePath, snapshot.OwnedFiles, cancellationToken);
			await FileSystemRetry.MoveDirectoryAsync(
				component.OriginalDestination, component.BackupPath, cancellationToken);
			component.BackupMoved = true;
			await VerifyBackupAsync(component, cancellationToken);
		}
		await FileSystemRetry.MoveDirectoryAsync(component.StagePath, component.Destination, cancellationToken);
		component.Committed = true;
	}

	private static async Task RollbackAsync(PreparedComponent component)
	{
		try
		{
			if (component.Committed && Directory.Exists(component.Destination))
			{
				await FileSystemRetry.DeleteDirectoryAsync(component.Destination, CancellationToken.None);
			}
			if (component.BackupMoved && Directory.Exists(component.BackupPath)
				&& !Directory.Exists(component.OriginalDestination))
			{
				await FileSystemRetry.MoveDirectoryAsync(
					component.BackupPath, component.OriginalDestination, CancellationToken.None);
			}
		}
		catch
		{
			// Continue restoring the other component. A retained backup remains recoverable.
		}
	}

	private async Task RollbackPathTransitionAsync(
		PathMutation? addedPathMutation,
		string? removedPathEntry)
	{
		if (removedPathEntry is not null)
		{
			try
			{
				await _pathIntegration.AddToUserPathAsync(removedPathEntry, CancellationToken.None);
			}
			catch
			{
				// Continue undoing a newly added entry. PATH restoration is best effort.
			}
		}
		if (addedPathMutation is not null)
		{
			try
			{
				await _pathIntegration.UndoAsync(addedPathMutation, CancellationToken.None);
			}
			catch
			{
				// Preserve the original installation error. PATH rollback is best effort.
			}
		}
	}

	private static void ValidateRecord(InstallationRecord record)
	{
		if (record is null
			|| record.SchemaVersion != InstallerConstants.InstallRecordSchemaVersion
			|| string.IsNullOrWhiteSpace(record.ProductId)
			|| record.ProductId.Length > 128
			|| string.IsNullOrWhiteSpace(record.ProductName)
			|| record.ProductName.Length > 128
			|| record.LocalizedNames is null
			|| !Guid.TryParse(record.InstallationId, out _)
			|| !Version.TryParse(record.ProductVersion, out _)
			|| record.ManifestFingerprint is null
			|| record.ManifestFingerprint.Length != 64
			|| !record.ManifestFingerprint.All(Uri.IsHexDigit)
			|| record.Components is null
			|| record.Components.Count == 0)
		{
			throw new InvalidDataException("Invalid VeroScript installation record.");
		}
		ValidateRecordLocalizedNames(record.LocalizedNames);
		var ids = new HashSet<string>(StringComparer.Ordinal);
		var roots = new List<string>();
		var totalFiles = 0;
		foreach (var component in record.Components)
		{
			if (component is null || component.Files is null
				|| string.IsNullOrWhiteSpace(component.Id)
				|| component.Id.Length > 64
				|| !ids.Add(component.Id) || string.IsNullOrWhiteSpace(component.RootPath)
				|| !Path.IsPathFullyQualified(component.RootPath))
			{
				throw new InvalidDataException("Invalid component in VeroScript installation record.");
			}
			var fullRoot = Path.GetFullPath(component.RootPath);
			if (PathsEqual(fullRoot, Path.GetPathRoot(fullRoot)!))
			{
				throw new InvalidDataException("An installation record cannot own a filesystem root.");
			}
			if (roots.Any(root => PathsEqual(root, fullRoot)
				|| PathSafety.IsWithinRoot(root, fullRoot)
				|| PathSafety.IsWithinRoot(fullRoot, root)))
			{
				throw new InvalidDataException("Installation record component roots overlap.");
			}
			roots.Add(fullRoot);
			var files = new HashSet<string>(PathSafety.RelativePathComparer);
			foreach (var file in component.Files)
			{
				var normalized = PathSafety.NormalizeRelativePath(file);
				if (normalized.Equals(InstallerConstants.InstallRecordFileName, StringComparison.OrdinalIgnoreCase)
					|| !files.Add(normalized))
				{
					throw new InvalidDataException("Duplicate file in VeroScript installation record.");
				}
			}
			totalFiles = checked(totalFiles + component.Files.Count);
			if (totalFiles > InstallerConstants.MaximumFileCount)
			{
				throw new InvalidDataException("The installation record contains too many files.");
			}
		}
		if (record.PathAdded)
		{
			var pathComponent = record.Components.SingleOrDefault(
				component => component.Id == record.PathComponentId);
			if (pathComponent is null || string.IsNullOrWhiteSpace(record.PathEntry)
				|| (!PathsEqual(pathComponent.RootPath, record.PathEntry)
					&& !PathSafety.IsWithinRoot(record.PathEntry, pathComponent.RootPath)))
			{
				throw new InvalidDataException("The installation record has invalid PATH ownership metadata.");
			}
		}
		else if (record.PathEntry is not null || record.PathComponentId is not null)
		{
			throw new InvalidDataException("The installation record has an unowned PATH entry.");
		}
		if (record.MaintenanceExecutableSha256 is { } maintenanceHash
			&& (record.Platform != "windows" || !InstalledApplications.IsHash(maintenanceHash)
				|| !InstallerProductCatalog.All.Any(product => product.ProductId == record.ProductId)))
			throw new InvalidDataException("The installation record has invalid maintenance ownership metadata.");
		FileAssociationRegistration.ValidateRecord(record);
	}

	private static async Task ValidateRecordLocationAndSiblingsAsync(
		string recordPath,
		InstallationRecord record,
		CancellationToken cancellationToken)
	{
		if (!Path.GetFileName(recordPath).Equals(
				InstallerConstants.InstallRecordFileName,
				OperatingSystem.IsWindows() ? StringComparison.OrdinalIgnoreCase : StringComparison.Ordinal))
		{
			throw new InvalidDataException("The installation record has an unexpected filename.");
		}
		var recordRoot = Path.GetDirectoryName(recordPath)
			?? throw new InvalidDataException("The install record has no parent directory.");
		if (!record.Components.Any(component => PathsEqual(component.RootPath, recordRoot)))
		{
			throw new InvalidDataException("The install record is not located in one of its component roots.");
		}

		foreach (var component in record.Components)
		{
			var root = Path.GetFullPath(component.RootPath);
			var siblingRecordPath = Path.Combine(root, InstallerConstants.InstallRecordFileName);
			PathSafety.EnsureUnlinkedAncestors(siblingRecordPath);
			var siblingRecord = await InstallerJson.ReadInstallationRecordAsync(siblingRecordPath, cancellationToken);
			ValidateRecord(siblingRecord);
			if (!RecordsDescribeSameInstallation(record, siblingRecord))
			{
				throw new InvalidDataException($"Component '{component.Id}' belongs to a different installation.");
			}
		}
	}

	private static bool RecordsDescribeSameInstallation(InstallationRecord left, InstallationRecord right)
	{
		if (left.InstallationId != right.InstallationId
			|| left.ProductId != right.ProductId
			|| left.ProductName != right.ProductName
			|| !LocalizedNamesEqual(left.LocalizedNames, right.LocalizedNames)
			|| left.ProductVersion != right.ProductVersion
			|| left.Platform != right.Platform
			|| left.Architecture != right.Architecture
			|| !left.ManifestFingerprint.Equals(right.ManifestFingerprint, StringComparison.OrdinalIgnoreCase)
			|| left.InstalledAtUtc != right.InstalledAtUtc
			|| left.PathAdded != right.PathAdded
			|| !OptionalPathsEqual(left.PathEntry, right.PathEntry)
			|| left.PathComponentId != right.PathComponentId
			|| left.MaintenanceExecutableSha256 != right.MaintenanceExecutableSha256
			|| System.Text.Json.JsonSerializer.Serialize(left.FileAssociations, InstallerJson.Options)
				!= System.Text.Json.JsonSerializer.Serialize(right.FileAssociations, InstallerJson.Options)
			|| left.Components.Count != right.Components.Count)
		{
			return false;
		}
		foreach (var component in left.Components)
		{
			var other = right.Components.SingleOrDefault(candidate => candidate.Id == component.Id);
			if (other is null || !PathsEqual(component.RootPath, other.RootPath)
				|| !component.Files.ToHashSet(PathSafety.RelativePathComparer)
					.SetEquals(other.Files.Select(PathSafety.NormalizeRelativePath)))
			{
				return false;
			}
		}
		return true;
	}

	private static bool OptionalPathsEqual(string? left, string? right) =>
		left is null || right is null ? left is null && right is null : PathsEqual(left, right);

	private static void ValidateRecordLocalizedNames(IReadOnlyDictionary<string, string> names)
	{
		if (names.Count > 128)
		{
			throw new InvalidDataException("The installation record has too many localized product names.");
		}

		foreach (var pair in names)
		{
			if (string.IsNullOrWhiteSpace(pair.Key) || pair.Key.Length > 64
				|| string.IsNullOrWhiteSpace(pair.Value) || pair.Value.Length > 128)
			{
				throw new InvalidDataException("The installation record has invalid localized product names.");
			}
		}
	}

	private static bool LocalizedNamesEqual(
		IReadOnlyDictionary<string, string> left,
		IReadOnlyDictionary<string, string> right) =>
		left.Count == right.Count && left.All(pair => right.TryGetValue(pair.Key, out var value) && value == pair.Value);

	private static bool PathsEqual(string left, string right) => string.Equals(
		Path.GetFullPath(left).TrimEnd(Path.DirectorySeparatorChar, Path.AltDirectorySeparatorChar),
		Path.GetFullPath(right).TrimEnd(Path.DirectorySeparatorChar, Path.AltDirectorySeparatorChar),
		OperatingSystem.IsWindows() ? StringComparison.OrdinalIgnoreCase : StringComparison.Ordinal);

	private sealed record SelectedComponent(
		InstallerComponent Component,
		IReadOnlyList<InstallerFile> Files,
		string Destination);

	private sealed class PreparedComponent(
		InstallerComponent component,
		string destination,
		string originalDestination,
		string stagePath,
		string backupPath,
		bool originalExisted)
	{
		public InstallerComponent Component { get; } = component;
		public string Destination { get; } = destination;
		public string OriginalDestination { get; } = originalDestination;
		public string StagePath { get; } = stagePath;
		public string BackupPath { get; } = backupPath;
		public bool OriginalExisted { get; } = originalExisted;
		public bool BackupMoved { get; set; }
		public bool Committed { get; set; }
		public UnownedSnapshot? Unowned { get; set; }
	}

	private sealed class UnownedSnapshot
	{
		public HashSet<string> OwnedFiles { get; }
		public HashSet<string> OwnedDirectories { get; } = new(PathSafety.RelativePathComparer);
		public HashSet<string> Directories { get; } = new(PathSafety.RelativePathComparer);
		public Dictionary<string, (string Hash, UnixFileMode? Mode)> Files { get; } = new(PathSafety.RelativePathComparer);

		public UnownedSnapshot(IEnumerable<string> ownedFiles)
		{
			OwnedFiles = ownedFiles.Select(PathSafety.NormalizeRelativePath).ToHashSet(PathSafety.RelativePathComparer);
			OwnedFiles.Add(InstallerConstants.InstallRecordFileName);
			foreach (var path in OwnedFiles)
				for (var separator = path.LastIndexOf('/'); separator > 0; separator = path.LastIndexOf('/', separator - 1))
					OwnedDirectories.Add(path[..separator]);
		}
	}

}
