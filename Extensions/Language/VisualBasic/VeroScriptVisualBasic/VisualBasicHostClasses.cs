// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

namespace VeroScript.VisualBasic;

public static partial class VisualBasicHost
{
	public static VisualBasicHostClass<T> RegisterClass<T>(this VeroScriptSession session, string name,
		string documentation = "", bool inheritable = false) where T : class
	{
		ArgumentNullException.ThrowIfNull(session);
		ArgumentException.ThrowIfNullOrWhiteSpace(name);
		uint id = session.RegisterHostType(new()
		{
			Name = name,
			Kind = VeroScriptHostTypeKind.Class,
			Documentation = documentation,
			Inheritable = inheritable
		});
		return new(session, id, name);
	}
}

public delegate void VisualBasicInstanceCallback<in T>(T instance, VeroScriptCallContext context,
	VeroScriptBorrowedValue result) where T : class;

public readonly record struct VisualBasicClassRegistration(Type ManagedType, string Name, uint TypeId);

public sealed class VisualBasicClassBindings
{
	private readonly VeroScriptSession session;
	private readonly IReadOnlyDictionary<Type, VisualBasicClassRegistration> classes;

	public VisualBasicClassBindings(VeroScriptSession session, IEnumerable<VisualBasicClassRegistration> classes)
	{
		ArgumentNullException.ThrowIfNull(session);
		ArgumentNullException.ThrowIfNull(classes);
		this.session = session;
		this.classes = classes.ToDictionary(binding => binding.ManagedType);
	}

	public VisualBasicHostClass<T> GetClass<T>() where T : class
	{
		if (!classes.TryGetValue(typeof(T), out VisualBasicClassRegistration binding))
		{
			throw new KeyNotFoundException($"No VeroScript class is registered for '{typeof(T).FullName}'.");
		}
		return new(session, binding.TypeId, binding.Name);
	}
}

public sealed class VisualBasicHostClass<T> where T : class
{
	private readonly VeroScriptSession session;

	internal VisualBasicHostClass(VeroScriptSession session, uint typeId, string name)
	{
		this.session = session;
		TypeId = typeId;
		Name = name;
		ScriptType = new(VeroScriptNativeTypeKind.HostObject, name);
	}

	public uint TypeId { get; }
	public string Name { get; }
	public VeroScriptNativeType ScriptType { get; }

	public void RegisterConstructor(IReadOnlyList<VeroScriptNativeParameter> parameters,
		Func<VeroScriptCallContext, T> factory)
	{
		ArgumentNullException.ThrowIfNull(factory);
		int separator = Name.LastIndexOf("::", StringComparison.Ordinal);
		string constructor = separator < 0 ? Name : Name[(separator + 2)..];
		Register(VeroScriptHostMemberKind.Constructor, constructor, ScriptType, parameters,
			(context, result) => SetInstance(result, factory(context)));
	}

	public void RegisterMethod(string name, VeroScriptNativeType returnType,
		IReadOnlyList<VeroScriptNativeParameter> parameters, VisualBasicInstanceCallback<T> callback) =>
		RegisterInstanceMember(VeroScriptHostMemberKind.Method, name, returnType, parameters, callback);

	public void RegisterStaticMethod(string name, VeroScriptNativeType returnType,
		IReadOnlyList<VeroScriptNativeParameter> parameters, VeroScriptNativeFunction callback) =>
		Register(VeroScriptHostMemberKind.StaticMethod, name, returnType, parameters, callback);

	public void RegisterField(string name, VeroScriptNativeType type, VisualBasicInstanceCallback<T> read) =>
		RegisterInstanceMember(VeroScriptHostMemberKind.Field, name, type, [], read);

	public void RegisterPropertyGetter(string name, VeroScriptNativeType type, VisualBasicInstanceCallback<T> read) =>
		RegisterInstanceMember(VeroScriptHostMemberKind.PropertyGetter, name, type, [], read);

	public void RegisterPropertySetter(string name, VeroScriptNativeType type, VisualBasicInstanceCallback<T> write)
	{
		ArgumentNullException.ThrowIfNull(type);
		RegisterInstanceMember(VeroScriptHostMemberKind.PropertySetter, name,
			VeroScriptNativeType.Void, [new(type)], write);
	}

	public void RegisterStaticConstant(string name, VeroScriptNativeType type, VeroScriptNativeFunction read) =>
		Register(VeroScriptHostMemberKind.StaticConstant, name, type, [], read);

	public void RegisterProtocol(VeroScriptHostTypeProtocolDefinition definition) =>
		session.RegisterHostProtocol(TypeId, definition);

	public VeroScriptValue CreateValue(T instance)
	{
		ArgumentNullException.ThrowIfNull(instance);
		_ = session.IsLoaded;
		var value = new VeroScriptValue();
		try
		{
			SetInstance(value, instance);
			return value;
		}
		catch
		{
			value.Dispose();
			throw;
		}
	}

	public VisualBasicHostInstance RegisterInstance(string getter, T instance)
	{
		ArgumentException.ThrowIfNullOrWhiteSpace(getter);
		var retained = new VisualBasicHostInstance(CreateValue(instance));
		try
		{
			session.RegisterHostFunction(new()
			{
				Name = getter,
				ReturnType = ScriptType,
				Callback = (_, result) => retained.CopyTo(result)
			});
			return retained;
		}
		catch
		{
			retained.Dispose();
			throw;
		}
	}

	public void SetInstance(VeroScriptValue destination, T instance)
	{
		ArgumentNullException.ThrowIfNull(destination);
		ArgumentNullException.ThrowIfNull(instance);
		destination.SetHostObject(TypeId, Name, instance);
	}

	private void RegisterInstanceMember(VeroScriptHostMemberKind kind, string name, VeroScriptNativeType returnType,
		IReadOnlyList<VeroScriptNativeParameter> parameters, VisualBasicInstanceCallback<T> callback)
	{
		ArgumentNullException.ThrowIfNull(callback);
		Register(kind, name, returnType, parameters, (context, result) =>
		{
			T instance = context.GetHostThis<T>() ?? throw new VeroScriptException(VeroScriptStatus.TypeMismatch,
				$"The receiver of '{Name}::{name}' is unavailable or has an incompatible managed type.");
			callback(instance, context, result);
		});
	}

	private void Register(VeroScriptHostMemberKind kind, string name, VeroScriptNativeType returnType,
		IReadOnlyList<VeroScriptNativeParameter> parameters, VeroScriptNativeFunction callback)
	{
		ArgumentException.ThrowIfNullOrWhiteSpace(name);
		ArgumentNullException.ThrowIfNull(returnType);
		ArgumentNullException.ThrowIfNull(parameters);
		ArgumentNullException.ThrowIfNull(callback);
		session.RegisterHostMember(TypeId, new()
		{
			Kind = kind,
			Name = name,
			ReturnType = returnType,
			Parameters = parameters,
			Callback = callback
		});
	}
}

public sealed class VisualBasicHostInstance : IDisposable
{
	private readonly object sync = new();
	private VeroScriptValue? value;

	internal VisualBasicHostInstance(VeroScriptValue value) => this.value = value;

	public VeroScriptValue CloneValue()
	{
		lock (sync)
		{
			return (value ?? throw new ObjectDisposedException(nameof(VisualBasicHostInstance))).Clone();
		}
	}

	internal void CopyTo(VeroScriptBorrowedValue result)
	{
		lock (sync)
		{
			result.Set(value ?? throw new ObjectDisposedException(nameof(VisualBasicHostInstance)));
		}
	}

	public void Dispose()
	{
		VeroScriptValue? released;
		lock (sync)
		{
			released = value;
			value = null;
		}
		released?.Dispose();
	}
}
