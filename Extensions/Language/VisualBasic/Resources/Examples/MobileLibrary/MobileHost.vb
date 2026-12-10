' SPDX-FileCopyrightText: VanstySanic
' SPDX-License-Identifier: MIT

Imports System
Imports System.Text
Imports VeroScript
Imports VeroScript.VisualBasic

Public NotInheritable Class VeroScriptMobileHost
	Private Sub New()
	End Sub

	Public Shared Function RunSmoke(stdlibDirectory As String) As String
		Dim output As New StringBuilder()
		Dim options As New VeroScriptSessionOptions With {
			.Print = Sub(line) output.AppendLine(line)
		}
		Using session As New VeroScriptSession(options)
			Dim config As New VeroScriptConfiguration With {
				.ExecutionBackend = VeroScriptExecutionBackend.Vm,
				.StandardLibrarySearchPaths = If(String.IsNullOrEmpty(stdlibDirectory), Array.Empty(Of String)(), {stdlibDirectory})
			}
			session.ApplyConfiguration(config)

			session.RegisterFunction(
				"host_step",
				VeroScriptNativeType.Int64,
				{
					New VeroScriptNativeParameter(VeroScriptNativeType.Int64, VeroScriptParameterFlags.Ref),
					New VeroScriptNativeParameter(VeroScriptNativeType.Int64)
				},
				Sub(context, result)
					Dim arg0 = context.GetMutableArgument(0)
					Dim updated = arg0.GetInt64() + context.GetArgument(1).GetInt64()
					arg0.Set(updated)
					Using argValue As New VeroScriptValue()
						argValue.Set(updated)
						Using nested = context.InvokeFunction("script_double", argValue)
							result.Set(nested.GetInt64())
						End Using
					End Using
				End Sub)

			Dim script = String.Join(Environment.NewLine, {
				"int64 counter = 9007199254740993i64;",
				"int64 script_double(int64 x) { return x * 2; }",
				"int64 bump(int64 delta) { int64 v = counter; int64 doubled = host_step(ref v, delta); counter = v; return doubled; }",
				"int main() { print(""vb-mobile:{}"", counter); return 0; }"
			})
			Dim loaded = session.LoadSource(script, "mobile-vb.vs")
			If Not loaded.Success Then
				Throw New InvalidOperationException("Failed to load VeroScript source on mobile.")
			End If
			Dim runResult = session.Run()
			If Not runResult.Success Then
				Throw New InvalidOperationException("Failed to run VeroScript main on mobile.")
			End If
			Using deltaValue As New VeroScriptValue()
				deltaValue.Set(5L)
				Dim response = session.CallFunction("bump", deltaValue)
				Using returned = response.ReturnValue
					If Not response.Result.Success Then
						Throw New InvalidOperationException("Failed to call bump on mobile.")
					End If
					output.Append("doubled=").Append(returned.GetInt64())
				End Using
			End Using
		End Using

		' Verify clean session recreation and explicit script exit reporting.
		Using exitSession As New VeroScriptSession()
			exitSession.ApplyConfiguration(New VeroScriptConfiguration With {.ExecutionBackend = VeroScriptExecutionBackend.Vm})
			Dim loaded = exitSession.LoadSource("int main() { exit(13); return 0; }", "mobile-vb-exit.vs")
			If Not loaded.Success Then
				Throw New InvalidOperationException("Failed to load exit script.")
			End If
			Dim exitResult = exitSession.Run()
			If Not exitResult.ExitRequested OrElse exitResult.ExitCode <> 13 Then
				Throw New InvalidOperationException($"Expected exit(13), got ExitRequested={exitResult.ExitRequested}, ExitCode={exitResult.ExitCode}.")
			End If
		End Using

		Return output.ToString()
	End Function
End Class
