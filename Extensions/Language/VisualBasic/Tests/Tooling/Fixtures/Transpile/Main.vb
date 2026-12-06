' SPDX-FileCopyrightText: VanstySanic
' SPDX-License-Identifier: MIT

Namespace Demo
	Public Module Entry
		Public Function Main() As Integer
			Dim total As Integer
			For i As Integer = 7 To 1 Step -2
				If i = 5 Then Continue For
				AddByRef(total, i)
			Next
			Dim outer As Integer = 10
			For outer = 1 To outer Step 2
				total += outer
			Next
			Dim index As Integer
			Do
				index += 1
			Loop Until index = 4

			Dim banner As String = Nothing
			Console.WriteLine(banner & "简体 ""VB"" {}")
			Return If(index = 4 AndAlso total = 36 AndAlso outer = 11 AndAlso OptionalValue() = 42, 0, 1)
		End Function
	End Module
End Namespace
