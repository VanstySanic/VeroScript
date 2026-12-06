' SPDX-FileCopyrightText: VanstySanic
' SPDX-License-Identifier: MIT

Imports VeroScript

Module Program
	Function Main(args As String()) As Integer
		Using session As New VeroScriptSession(New VeroScriptSessionOptions With {
			.Print = AddressOf Console.Write,
			.Diagnostic = AddressOf Console.Error.WriteLine
		})
			If args.Length > 0 Then session.SetVmBackend(args(0))
			session.RegisterFunction("host_add", VeroScriptNativeType.Int32,
				{New VeroScriptNativeParameter(VeroScriptNativeType.Int32), New VeroScriptNativeParameter(VeroScriptNativeType.Int32)},
				Sub(context, result) result.Set(context.GetArgument(0).GetInt32() + context.GetArgument(1).GetInt32()))
			Dim loaded = session.LoadSource("int main() { print(""result: {}"", host_add(19, 23)); return 0; }")
			If Not loaded.Success Then Return 1
			Dim execution = session.Run()
			Return If(execution.Success, execution.ExitCode, 1)
		End Using
	End Function
End Module
