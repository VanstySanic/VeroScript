// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

using System.Reflection;
using System.Security.Cryptography;
using VeroScriptInstaller.Core;

namespace VeroScriptInstaller;

internal sealed class EmbeddedInstallerBundle : IDisposable
{
	internal const string ResourceName = "VeroScriptInstaller.EmbeddedBundle.zip";
	private const string BundleHashKey = "VeroScriptInstaller.BundleSha256";
	private const string BundlePartCountKey = "VeroScriptInstaller.BundlePartCount";
	internal const string ExternalBundleName = "VeroScriptInstaller.Payload.zip";
	private const string ExternalBundleHashKey = "VeroScriptInstaller.ExternalBundleSha256";
	private const long PartSizeLimit = 1024L * 1024 * 1024;
	private const int PartCountLimit = 32;

	internal static void VerifyMaintenanceSource()
	{
		if (MaintenanceSource() is not { } maintenance) return;
		using var file = File.OpenRead(maintenance.ExecutablePath);
		if (!Convert.ToHexString(SHA256.HashData(file)).Equals(maintenance.Sha256, StringComparison.OrdinalIgnoreCase))
			throw new InvalidDataException("The embedded maintenance executable checksum differs from its assembly metadata.");
	}

	internal static InstallerMaintenanceSource? MaintenanceSource()
	{
		var hash = typeof(EmbeddedInstallerBundle).Assembly.GetCustomAttributes<AssemblyMetadataAttribute>()
			.SingleOrDefault(attribute => attribute.Key == "VeroScriptInstaller.MaintenanceSha256")?.Value;
		return hash is null ? null : new(
			Path.Combine(AppContext.BaseDirectory, "VeroScriptInstaller.Maintenance.exe"), hash);
	}

	private EmbeddedInstallerBundle(string root, string manifestPath)
	{
		Root = root;
		ManifestPath = manifestPath;
	}

	internal string Root { get; }
	internal string ManifestPath { get; }

	internal static bool IsAvailable => Assembly.GetExecutingAssembly().GetManifestResourceInfo(ResourceName) is not null
		|| ContentHash(BundleHashKey) is not null || ContentHash(ExternalBundleHashKey) is not null;

	private static string? ContentHash(string key) => Assembly.GetExecutingAssembly()
		.GetCustomAttributes<AssemblyMetadataAttribute>().SingleOrDefault(attribute => attribute.Key == key)?.Value;

	private static byte[] ParseContentHash(string expectedHash)
	{
		byte[] expected;
		try
		{
			expected = Convert.FromHexString(expectedHash);
		}
		catch (FormatException error)
		{
			throw new InvalidDataException("The installer bundle content hash is invalid.", error);
		}
		if (expected.Length != SHA256.HashSizeInBytes)
		{
			throw new InvalidDataException("The installer bundle content hash is invalid.");
		}
		return expected;
	}

	private static FileStream OpenContentFile(string path)
	{
		var info = new FileInfo(path);
		if (info.LinkTarget is not null || (info.Exists && (info.Attributes & FileAttributes.ReparsePoint) != 0))
		{
			throw new InvalidDataException("The installer bundle content must not be a link.");
		}
		return new FileStream(path, FileMode.Open, FileAccess.Read, FileShare.Read, 1024 * 1024, FileOptions.SequentialScan);
	}

	private static Stream VerifyContent(Stream stream, byte[] expected)
	{
		if (!CryptographicOperations.FixedTimeEquals(SHA256.HashData(stream), expected))
		{
			throw new InvalidDataException("The installer bundle content does not match this installer.");
		}
		stream.Position = 0;
		return stream;
	}

	internal static Stream OpenExternalFile(string directory, string expectedHash)
	{
		var expected = ParseContentHash(expectedHash);
		var path = Path.Combine(Path.GetFullPath(directory), ExternalBundleName);
		var info = new FileInfo(path);
		if (info.Exists && (info.Length < 1 || info.Length > PartCountLimit * PartSizeLimit))
		{
			throw new InvalidDataException("The external installer bundle size is invalid.");
		}
		var file = OpenContentFile(path);
		try
		{
			if (file.Length < 1 || file.Length > PartCountLimit * PartSizeLimit)
			{
				throw new InvalidDataException("The external installer bundle size is invalid.");
			}
			return VerifyContent(file, expected);
		}
		catch
		{
			file.Dispose();
			throw;
		}
	}

	internal static Stream OpenBundledFile(string directory, string expectedHash, int partCount = 1)
	{
		if (partCount < 1 || partCount > PartCountLimit)
		{
			throw new InvalidDataException("The installer bundle content part count is invalid.");
		}
		var expected = ParseContentHash(expectedHash);
		var parts = new List<FileStream>();
		try
		{
			for (var index = 0; index < partCount; ++index)
			{
				var path = Path.Combine(Path.GetFullPath(directory), ResourceName + "." + index.ToString("D4", System.Globalization.CultureInfo.InvariantCulture));
				var part = OpenContentFile(path);
				parts.Add(part);
				if (part.Length < 1 || part.Length > PartSizeLimit)
				{
					throw new InvalidDataException("The installer bundle content part size is invalid.");
				}
			}
			return VerifyContent(new BundlePartsStream(parts), expected);
		}
		catch
		{
			foreach (var part in parts)
			{
				part.Dispose();
			}
			throw;
		}
	}

	internal static EmbeddedInstallerBundle Open()
	{
		var assembly = Assembly.GetExecutingAssembly();
		var embeddedHash = ContentHash(BundleHashKey);
		var externalHash = ContentHash(ExternalBundleHashKey);
		Stream stream;
		if (externalHash is not null)
		{
			if (!OperatingSystem.IsLinux() || embeddedHash is not null || assembly.GetManifestResourceInfo(ResourceName) is not null)
			{
				throw new InvalidDataException("An external installer bundle requires a Linux host without an embedded payload.");
			}
			// The managed assembly may be in the apphost's extraction cache. The ZIP stays beside the apphost.
			var directory = Path.GetDirectoryName(Environment.ProcessPath)
				?? throw new InvalidDataException("Could not locate the installer executable.");
			stream = OpenExternalFile(directory, externalHash);
		}
		else
		{
			stream = assembly.GetManifestResourceStream(ResourceName)
				?? (embeddedHash is not null
					? OpenBundledFile(AppContext.BaseDirectory, embeddedHash, ContentPartCount())
					: throw new InvalidDataException("This installer does not contain an embedded VeroScript bundle."));
		}
		// Linux /tmp can be RAM-backed. Expand beside the private single-file extraction cache.
		var parent = OperatingSystem.IsLinux() && (embeddedHash is not null || externalHash is not null)
			? Path.Combine(AppContext.BaseDirectory, "VeroScriptInstaller.Unpack")
			: Path.Combine(Path.GetTempPath(), "VeroScriptInstaller");
		var root = Path.Combine(parent, $"bundle-{Environment.ProcessId}-{Guid.NewGuid():N}");
		try
		{
			using (stream)
			{
				var manifest = InstallerBundleArchive.ExtractAndVerifyAsync(stream, root)
					.GetAwaiter().GetResult();
				return new EmbeddedInstallerBundle(root, manifest);
			}
		}
		catch
		{
			TryDelete(root);
			throw;
		}
	}

	public void Dispose() => TryDelete(Root);

	private static int ContentPartCount()
	{
		var text = Assembly.GetExecutingAssembly().GetCustomAttributes<AssemblyMetadataAttribute>()
			.SingleOrDefault(attribute => attribute.Key == BundlePartCountKey)?.Value;
		return int.TryParse(text, System.Globalization.NumberStyles.None, System.Globalization.CultureInfo.InvariantCulture, out var count)
			? count : throw new InvalidDataException("The installer bundle content part count is missing.");
	}

	/// <summary>Seek across bounded files without buffering the ZIP in memory or making another disk copy.</summary>
	private sealed class BundlePartsStream : Stream
	{
		private readonly List<FileStream> parts;
		private readonly long[] offsets;
		private long position;
		private bool disposed;

		internal BundlePartsStream(List<FileStream> parts)
		{
			this.parts = parts;
			offsets = new long[parts.Count + 1];
			for (var index = 0; index < parts.Count; ++index)
			{
				offsets[index + 1] = checked(offsets[index] + parts[index].Length);
			}
		}

		public override bool CanRead => !disposed;
		public override bool CanSeek => !disposed;
		public override bool CanWrite => false;
		public override long Length { get { ObjectDisposedException.ThrowIf(disposed, this); return offsets[^1]; } }
		public override long Position { get => position; set => Seek(value, SeekOrigin.Begin); }
		public override void Flush() { ObjectDisposedException.ThrowIf(disposed, this); }
		public override int Read(byte[] buffer, int offset, int count) => Read(buffer.AsSpan(offset, count));
		public override int Read(Span<byte> buffer)
		{
			ObjectDisposedException.ThrowIf(disposed, this);
			var total = 0;
			while (!buffer.IsEmpty && position < Length)
			{
				var index = Array.BinarySearch(offsets, position);
				if (index < 0)
				{
					index = ~index - 1;
				}
				var part = parts[index];
				var partPosition = position - offsets[index];
				if (part.Position != partPosition)
				{
					part.Position = partPosition;
				}
				var read = part.Read(buffer[..(int)Math.Min(buffer.Length, offsets[index + 1] - position)]);
				if (read == 0)
				{
					throw new EndOfStreamException("The installer bundle content was truncated.");
				}
				position += read;
				total += read;
				buffer = buffer[read..];
			}
			return total;
		}
		public override long Seek(long offset, SeekOrigin origin)
		{
			ObjectDisposedException.ThrowIf(disposed, this);
			var next = origin switch
			{
				SeekOrigin.Begin => offset,
				SeekOrigin.Current => checked(position + offset),
				SeekOrigin.End => checked(Length + offset),
				_ => throw new ArgumentOutOfRangeException(nameof(origin))
			};
			if (next < 0)
			{
				throw new IOException("Cannot seek before the installer bundle content.");
			}
			return position = next;
		}
		public override void SetLength(long value) => throw new NotSupportedException();
		public override void Write(byte[] buffer, int offset, int count) => throw new NotSupportedException();
		protected override void Dispose(bool disposing)
		{
			if (disposing && !disposed)
			{
				foreach (var part in parts)
				{
					part.Dispose();
				}
				disposed = true;
			}
			base.Dispose(disposing);
		}
	}

	private static void TryDelete(string path)
	{
		try
		{
			if (Directory.Exists(path))
			{
				Directory.Delete(path, recursive: true);
			}
			var parent = Path.GetDirectoryName(path);
			if (parent is not null && Directory.Exists(parent)
				&& !Directory.EnumerateFileSystemEntries(parent).Any())
			{
				Directory.Delete(parent);
			}
		}
		catch
		{
			// A unique temporary bundle cannot shadow another run. Cleanup is best effort
			// because virus scanners may briefly retain extracted native binaries on Windows.
		}
	}
}
