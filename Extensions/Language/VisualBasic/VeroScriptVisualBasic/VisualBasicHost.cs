// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

namespace VeroScript.VisualBasic;

public static partial class VisualBasicHost
{
	public static VeroScriptPackage ReadPackage(byte[] bytes)
	{
		ArgumentNullException.ThrowIfNull(bytes);
		return VeroScriptPackage.Read(bytes);
	}

	public static void DeserializeObjectBytes(this VeroScriptSession session, VeroScriptValue instance,
		byte[] bytes, uint encodedVersion)
	{
		ArgumentNullException.ThrowIfNull(session);
		ArgumentNullException.ThrowIfNull(bytes);
		session.DeserializeObject(instance, bytes, encodedVersion);
	}

	public static void SetSerializedBytes(this VeroScriptExternalSerializeContext context, byte[] bytes)
	{
		ArgumentNullException.ThrowIfNull(context);
		ArgumentNullException.ThrowIfNull(bytes);
		context.SetBytes(bytes);
	}

	public static byte[] ReadBytes(this VeroScriptMemoryLease lease, int offset, int count)
	{
		ArgumentNullException.ThrowIfNull(lease);
		try
		{
			return lease.Bytes.Slice(offset, count).ToArray();
		}
		finally
		{
			GC.KeepAlive(lease);
		}
	}

	public static void WriteBytes(this VeroScriptMemoryLease lease, int offset, byte[] bytes)
	{
		ArgumentNullException.ThrowIfNull(lease);
		ArgumentNullException.ThrowIfNull(bytes);
		try
		{
			bytes.AsSpan().CopyTo(lease.WritableBytes.Slice(offset, bytes.Length));
		}
		finally
		{
			GC.KeepAlive(lease);
		}
	}
}
