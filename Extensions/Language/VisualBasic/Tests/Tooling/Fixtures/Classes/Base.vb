' SPDX-FileCopyrightText: VanstySanic
' SPDX-License-Identifier: MIT

Namespace BaseTypes
	Public Class Parent
		Protected State As Integer = Order.Mark(1)

		Public Sub New(initial As Integer)
			State = initial
			Order.Mark(2)
		End Sub

		Public Overridable Function Read() As Integer
			Return State
		End Function

		Public Function ReadBase() As Integer
			Return MyClass.Read()
		End Function
	End Class
End Namespace

Public Module Order
	Public Trace As Integer

	Public Function Mark(digit As Integer) As Integer
		Trace = Trace * 10 + digit
		Return digit
	End Function
End Module
