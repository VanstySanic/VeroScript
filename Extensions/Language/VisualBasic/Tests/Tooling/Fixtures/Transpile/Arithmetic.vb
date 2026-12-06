' SPDX-FileCopyrightText: VanstySanic
' SPDX-License-Identifier: MIT

Namespace Demo
	Public Module Arithmetic
		Public Sub AddByRef(ByRef result As Integer, value As Integer)
			result += value
		End Sub

		Public Function OptionalValue(Optional value As Integer = 6) As Integer
			optionalvalue = value * 7
		End Function
	End Module
End Namespace
