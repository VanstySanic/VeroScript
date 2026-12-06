' SPDX-FileCopyrightText: VanstySanic
' SPDX-License-Identifier: MIT

Imports VeroScript.Generated

Module Program
	Function Main() As Integer
		Dim before = Globalization.CultureInfo.CurrentCulture
		If VbAotEntry.Run("hello", "世界") <> 42 Then Return 1
		If VbAotEntry.Run("again") <> 41 Then Return 2
		If Not before.Equals(Globalization.CultureInfo.CurrentCulture) Then Return 3
		Dim inputEncoding = Console.InputEncoding
		Dim outputEncoding = Console.OutputEncoding
		Try
			Console.InputEncoding = Text.Encoding.Unicode
			Console.OutputEncoding = Text.Encoding.Unicode
			If VbBoundAotEntry.Run() <> 42 OrElse HostCounter.Existing().Current <> 14 Then Return 4
			If Console.InputEncoding.CodePage <> 1200 OrElse Console.OutputEncoding.CodePage <> 1200 Then Return 6
		Finally
			Console.InputEncoding = inputEncoding
			Console.OutputEncoding = outputEncoding
		End Try
		Dim translated = VbClassAotEntry.Run()
		If translated <> 0 Then Throw New InvalidOperationException($"Translated class AOT exit {translated}")
		If VbClassAotEntry.Run() <> 0 Then Return 5
		Console.WriteLine("Visual Basic AOT consumer passed.")
		Return 0
	End Function
End Module
